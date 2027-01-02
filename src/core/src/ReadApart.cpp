// Lane importfuzz1 (docs/lanes/importfuzz1.md): see ReadApart.h.
#include "ReadApart.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <new>
#include <optional>
#include <set>
#include <sstream>
#include <thread>

#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Builder.hxx>
#include <BinTools.hxx>
#include <Bnd_Box.hxx>
#include <Message_ProgressScope.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Iterator.hxx>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
extern char** environ;
#endif

#include "sbr/InputGuard.h"
#include "sbr/KernelError.h"
#include "sbr/ReadWorker.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Progress.h"

// The sanitizers reserve terabytes of addresses: no limit of memory can be set beside them.
#if defined(__SANITIZE_ADDRESS__)
#define SBR_SANITIZED 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define SBR_SANITIZED 1
#endif
#endif

namespace sbr {
namespace {
namespace fs = std::filesystem;
using json = nlohmann::json;

std::mutex gLock;
std::optional<std::string> gWorker;
std::atomic<bool> gIsWorker{false};  // in the worker itself: no worker of a worker
std::atomic<ReadWorkerTrouble> gTrouble{ReadWorkerTrouble::None};  // lane base522

std::string besideThisProgram() {
#ifdef _WIN32
  std::wstring path(32768, L'\0');
  const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
  if (n == 0 || n >= path.size()) return {};
  path.resize(n);
  const fs::path worker = fs::path(path).parent_path() / L"sbr_cli.exe";
#else
  std::error_code error;
  const fs::path self = fs::read_symlink("/proc/self/exe", error);
  if (error) return {};
  const fs::path worker = self.parent_path() / "sbr_cli";
#endif
  std::error_code none;
  return fs::is_regular_file(worker, none) ? worker.u8string() : std::string();
}

// Said by someone that there is to be none (the tests; SBR_READ_WORKER empty).
bool turnedOff() {
  std::lock_guard<std::mutex> lock(gLock);
  return gWorker || std::getenv("SBR_READ_WORKER");
}

std::string textOf(const fs::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  const std::streamoff size = in ? static_cast<std::streamoff>(in.tellg()) : -1;
  if (size <= 0) return {};
  std::string bytes(static_cast<std::size_t>(size), '\0');
  in.seekg(0);
  return in.read(bytes.data(), size) ? bytes : std::string();
}
bool put(const fs::path& path, const std::string& bytes) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  return out && out.write(bytes.data(), static_cast<std::streamsize>(bytes.size())) && out.flush();
}

enum class End { NotStarted, Done, Broke, Late, Stopped };

// The worker run to its end, no longer than `seconds`. While it reads, the window stays alive and its 「中止」 works.
End runToEnd(const std::string& worker, const fs::path& request, const fs::path& answer, const geom::apart::Room& room) {
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(room.seconds);
  Message_ProgressScope progress(geom::progressRange(), "reading", 200, Standard_True);
#ifdef _WIN32
  STARTUPINFOW startup{};
  startup.cb = sizeof startup;
  std::wstring command = L"\"" + fs::u8path(worker).wstring() + L"\" --read-file \"" + request.wstring() + L"\" \"" + answer.wstring() + L"\"";
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup, &process))
    return End::NotStarted;
  // Ended with this program, however it ends, and with no more memory than it was given.
  const HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_PROCESS_MEMORY | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
    limits.ProcessMemoryLimit = static_cast<SIZE_T>(room.megabytes) << 20;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);
    AssignProcessToJobObject(job, process.hProcess);
  }
  ResumeThread(process.hThread);
  CloseHandle(process.hThread);
  End end = End::Broke;
  for (;;) {
    if (WaitForSingleObject(process.hProcess, 30) == WAIT_OBJECT_0) {
      DWORD code = 1;
      if (GetExitCodeProcess(process.hProcess, &code) && code == 0) end = End::Done;
      break;
    }
    progress.Next();
    if (progress.UserBreak()) end = End::Stopped;
    else if (std::chrono::steady_clock::now() > until) end = End::Late;
    else continue;
    TerminateProcess(process.hProcess, 1);
    WaitForSingleObject(process.hProcess, 5000);
    break;
  }
  CloseHandle(process.hProcess);
  if (job) CloseHandle(job);
  return end;
#else
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
  posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
  if (!std::getenv("SBR_READ_WORKER_SAYS")) posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
  std::vector<std::string> args = {worker, "--read-file", request.u8string(), answer.u8string()};
  std::vector<char*> argv;
  for (std::string& a : args) argv.push_back(a.data());
  argv.push_back(nullptr);
  pid_t pid = 0;
  const bool started = posix_spawn(&pid, worker.c_str(), &actions, nullptr, argv.data(), environ) == 0;
  posix_spawn_file_actions_destroy(&actions);
  if (!started) return End::NotStarted;
  for (int waited = 0;; ++waited) {
    int status = 0;
    const pid_t ended = waitpid(pid, &status, WNOHANG);
    if (ended == pid) {
      if (WIFEXITED(status) && WEXITSTATUS(status) == 127) return End::NotStarted;
      return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? End::Done : End::Broke;
    }
    if (ended < 0 && errno != EINTR) return End::Broke;
    std::this_thread::sleep_for(std::chrono::milliseconds(waited < 50 ? 2 : 30));
    End end = End::Done;
    if (waited >= 50) {
      progress.Next();
      if (progress.UserBreak()) end = End::Stopped;
    }
    if (std::chrono::steady_clock::now() > until) end = End::Late;
    if (end == End::Done) continue;
    kill(pid, SIGKILL);
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return end;
  }
#endif
}

struct Answer {
  json said;
  std::string shapes;  // BinTools' exact form of all the parts as one compound (a shape used twice stays one)
};

const char* const kMagic = "SBRREAD1";

// Lane base522: a worker that ended badly: was it the file, or is the program itself not let run (an antivirus that ends it or takes
// its answer away, a DLL gone)? A good house was refused as broken then. It is asked for a greeting, with no file to read.
bool workerAnswers(const std::string& worker, const fs::path& folder) {
  const fs::path request = folder / "hello.json", answer = folder / "hello.bin";
  geom::apart::Room room;
  room.seconds = 20, room.megabytes = 768;
  if (!put(request, json{{"kind", "hello"}, {"path", ""}, {"options", json::object()}, {"megabytes", room.megabytes}}.dump())) return false;
  const End end = runToEnd(worker, request, answer, room);
  return end == End::Stopped || (end == End::Done && textOf(answer).compare(0, 8, kMagic) == 0);
}

// One file read there. Nothing: no worker. A failure: why it is refused.
std::optional<Result<Answer>> ask(const std::string& kind, const std::string& path, json options, int patience = 1) {
  using R = Result<Answer>;
  if (gIsWorker) return std::nullopt;
  const std::string worker = readWorker();
  if (worker.empty()) {
    gTrouble = turnedOff() ? ReadWorkerTrouble::None : ReadWorkerTrouble::Missing;
    return std::nullopt;
  }
  if (const std::string why = whyNotRead(path); !why.empty()) return R::failure(why);
  std::error_code ec;
  const fs::path base = fs::temp_directory_path(ec);
  if (ec) return std::nullopt;
  static std::atomic<unsigned> serial{0};
#ifdef _WIN32
  const auto self = static_cast<unsigned long long>(GetCurrentProcessId());
#else
  const auto self = static_cast<unsigned long long>(getpid());
#endif
  const fs::path folder = base / ("sbr-read-" + std::to_string(self) + "-" + std::to_string(++serial) + "-" +
                                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFF));
  if (!fs::create_directory(folder, ec) || ec) return std::nullopt;
  struct Gone {
    fs::path folder;
    ~Gone() {
      std::error_code none;
      fs::remove_all(folder, none);
    }
  } gone{folder};
#ifndef _WIN32
  fs::permissions(folder, fs::perms::owner_all, ec);  // a drawing of somebody's house: for this person only
#endif
  geom::apart::Room room = geom::apart::roomFor(fs::file_size(fs::u8path(path), ec), patience);
  const fs::path request = folder / "request.json", answer = folder / "answer.bin";
  if (!put(request, json{{"kind", kind}, {"path", fs::absolute(fs::u8path(path), ec).u8string()}, {"options", std::move(options)}, {"megabytes", room.megabytes}}.dump(-1, ' ', false, json::error_handler_t::replace)))
    return std::nullopt;
  // (the first time it is started, an antivirus looks at it: not the file's time)
  static std::atomic<bool> startedBefore{false};
  if (!startedBefore.exchange(true)) room.seconds += 15;
  const End end = runToEnd(worker, request, answer, room);
  const std::string bytes = end == End::Done ? textOf(answer) : std::string();
  const bool whole = bytes.size() >= 16 && bytes.compare(0, 8, kMagic) == 0;
  if (end == End::NotStarted) {
    gTrouble = ReadWorkerTrouble::NotStarted;
    return std::nullopt;
  }
  if ((end == End::Broke || end == End::Late || (end == End::Done && !whole)) && !workerAnswers(worker, folder)) {
    gTrouble = ReadWorkerTrouble::Stopped;
    return std::nullopt;
  }
  gTrouble = ReadWorkerTrouble::None;
  switch (end) {
    case End::NotStarted: break;
    case End::Stopped: return R::failure(geom::kCancelledMessage);
    case End::Late: return R::failure(refusedFile(path, "大きさに見合う時間（" + std::to_string(room.seconds) + " 秒）で読み終わりません"));
    case End::Broke: return R::failure(refusedFile(path, "ファイルの中身が壊れています（別に動かした読み取りが、途中で止まりました）"));
    case End::Done: break;
  }
  std::uint64_t length = 0;
  if (!whole) return R::failure(refusedFile(path, "読み取った結果を受け取れませんでした"));
  std::memcpy(&length, bytes.data() + 8, 8);
  if (length > bytes.size() - 16) return R::failure(refusedFile(path, "読み取った結果を受け取れませんでした"));
  Answer out;
  out.said = json::parse(bytes.data() + 16, bytes.data() + 16 + length, nullptr, false);
  if (!out.said.is_object()) return R::failure(refusedFile(path, "読み取った結果を受け取れませんでした"));
  // (each reader says it its own way, most of them in the kernel's)
  if (const std::string said = out.said.value("error", std::string()); said.find("out of memory") != std::string::npos || said.find("bad_alloc") != std::string::npos)
    return R::failure(refusedFile(path, "大きさに見合うメモリ（" + std::to_string(room.megabytes) + " MB）で読み終わりません"));
  out.shapes = bytes.substr(16 + static_cast<std::size_t>(length));
  return out;
}

// --- what goes over ------------------------------------------------------------------------------------------------------

json colorJson(const geom::ColladaColor& c) { return {c.r, c.g, c.b, c.a}; }
geom::ColladaColor colorOf(const json& j) { return {j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>(), j.at(3).get<double>()}; }

json partJson(const geom::NamedShape& p) {
  json j = {{"name", cleanUtf8(p.name)}, {"layer", cleanUtf8(p.layer)}};
  if (p.color) j["color"] = *p.color;
  for (const auto& [k, v] : p.texts) j["texts"].push_back({cleanUtf8(k), cleanUtf8(v)});
  return j;
}
void partFrom(const json& j, geom::NamedShape& p) {
  p.name = j.at("name").get<std::string>();
  p.layer = j.at("layer").get<std::string>();
  if (j.contains("color")) p.color = j.at("color").get<std::array<double, 3>>();
  if (j.contains("texts"))
    for (const json& t : j.at("texts")) p.texts.emplace_back(t.at(0).get<std::string>(), t.at(1).get<std::string>());
}
json partJson(const geom::ColladaPart& p) {
  json j = {{"name", cleanUtf8(p.name)}, {"color", colorJson(p.color)}};
  for (const auto& [i, c] : p.faceColors) j["faces"].push_back({i, colorJson(c)});
  return j;
}
void partFrom(const json& j, geom::ColladaPart& p) {
  p.name = j.at("name").get<std::string>();
  p.color = colorOf(j.at("color"));
  if (j.contains("faces"))
    for (const json& f : j.at("faces")) p.faceColors.emplace_back(f.at(0).get<int>(), colorOf(f.at(1)));
}

template <class Part>
std::string partsAnswer(const Result<std::vector<Part>>& read, json report) {
  json said = {{"ok", read.ok()}, {"report", std::move(report)}};
  std::string shapes;
  if (!read) said["error"] = cleanUtf8(read.error());
  else {
    BRep_Builder builder;
    TopoDS_Compound all;
    builder.MakeCompound(all);
    said["parts"] = json::array();
    for (const Part& p : *read) {
      if (p.shape.IsNull()) continue;
      (void)geom::exactBounds(p.shape);  // used once here, as the model will
      said["parts"].push_back(partJson(p));
      builder.Add(all, p.shape);
    }
    std::ostringstream out(std::ios::out | std::ios::binary);
    BinTools::Write(all, out, Standard_True, Standard_False, BinTools_FormatVersion_CURRENT);  // (a shape may be only its triangles)
    shapes = out.str();
  }
  const std::string text = said.dump(-1, ' ', false, json::error_handler_t::replace);
  const std::uint64_t length = text.size();
  std::string bytes = kMagic;
  bytes.append(reinterpret_cast<const char*>(&length), 8);
  return bytes + text + shapes;
}

template <class Part>
Result<std::vector<Part>> partsIn(const std::string& path, const Answer& answer) {
  using R = Result<std::vector<Part>>;
  try {
    if (!answer.said.at("ok").get<bool>()) return R::failure(answer.said.at("error").get<std::string>());
    TopoDS_Shape all;
    std::istringstream in(answer.shapes, std::ios::in | std::ios::binary);
    BinTools::Read(all, in);
    std::vector<Part> out;
    const json& parts = answer.said.at("parts");
    if (!all.IsNull())
      for (TopoDS_Iterator it(all); it.More(); it.Next()) {
        Part p;
        p.shape = it.Value();
        partFrom(parts.at(out.size()), p);
        out.push_back(std::move(p));
      }
    if (out.size() == parts.size()) return out;
  } catch (const Standard_Failure&) {
  } catch (const std::exception&) {
  }
  return R::failure(refusedFile(path, "読み取った結果を受け取れませんでした"));
}

json reportJson(const geom::DxfImportReport& r) {
  return {{"imported", r.imported}, {"paper", r.paperSpace}, {"units", r.unitsKnown}, {"scale", r.scaleToMm}, {"omitted", r.omitted}, {"converted", r.convertedFrom}, {"gathered", r.gathered}};
}
void reportFrom(const json& j, geom::DxfImportReport& r) {
  r.imported = j.at("imported"), r.paperSpace = j.at("paper"), r.unitsKnown = j.at("units"), r.scaleToMm = j.at("scale"), r.gathered = j.at("gathered");
  r.omitted = j.at("omitted").get<std::map<std::string, int>>();
  r.convertedFrom = j.at("converted").get<std::string>();
}
json reportJson(const geom::JwwImportReport& r) { return {{"version", r.version}, {"imported", r.imported}, {"omitted", r.omitted}, {"gathered", r.gathered}}; }
void reportFrom(const json& j, geom::JwwImportReport& r) {
  r.version = j.at("version"), r.imported = j.at("imported"), r.gathered = j.at("gathered");
  r.omitted = j.at("omitted").get<std::map<std::string, int>>();
}
json reportJson(const geom::Import3dmReport& r) {
  return {{"objects", r.objects}, {"imported", r.imported}, {"failed", r.failed}, {"partial", r.partial}, {"faces", r.skippedFaces},
          {"trims", r.skippedTrims}, {"unsupported", r.unsupported}, {"units", r.units}, {"scale", r.scaleToMm}};
}
void reportFrom(const json& j, geom::Import3dmReport& r) {
  r.objects = j.at("objects"), r.imported = j.at("imported"), r.failed = j.at("failed"), r.partial = j.at("partial");
  r.skippedFaces = j.at("faces"), r.skippedTrims = j.at("trims"), r.scaleToMm = j.at("scale");
  r.unsupported = j.at("unsupported").get<std::map<std::string, int>>();
  r.units = j.at("units").get<std::string>();
}
json reportJson(const geom::ColladaReport& r) {
  return {{"units", r.units}, {"scale", r.scaleToMm}, {"up", r.upAxis}, {"parts", r.parts}, {"triangles", r.triangles}, {"lines", r.lines},
          {"solids", r.solids}, {"degenerate", r.degenerate}, {"textured", r.textured}, {"unsupported", r.unsupported}};
}
void reportFrom(const json& j, geom::ColladaReport& r) {
  r.units = j.at("units").get<std::string>(), r.upAxis = j.at("up").get<std::string>();
  r.scaleToMm = j.at("scale"), r.parts = j.at("parts"), r.triangles = j.at("triangles"), r.lines = j.at("lines");
  r.solids = j.at("solids"), r.degenerate = j.at("degenerate"), r.textured = j.at("textured");
  r.unsupported = j.at("unsupported").get<std::map<std::string, int>>();
}

struct NoReport {};
void reportFrom(const json&, NoReport&) {}
void reportFrom(const json& j, std::string& missing) { missing = j.get<std::string>(); }

template <class Part, class Report>
std::optional<Result<std::vector<Part>>> askParts(const std::string& kind, const std::string& path, json options, Report& report, int patience = 1) {
  const auto answer = ask(kind, path, std::move(options), patience);
  if (!answer) return std::nullopt;
  if (!*answer) return Result<std::vector<Part>>::failure(answer->error());
  try {
    reportFrom((*answer)->said.at("report"), report);
  } catch (const std::exception&) {
  }
  return partsIn<Part>(path, **answer);
}

// --- the worker's side ---------------------------------------------------------------------------------------------------

// Measured and meshed once, as the screen will: a shape that reads, and ends the program when it is drawn, is found here.
void tryOut(const doc::Document& document) {
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull()) continue;
    const Bnd_Box box = geom::exactBounds(o.shape);
    if (box.IsVoid()) continue;
    const double size = std::sqrt(box.SquareExtent());
    BRepMesh_IncrementalMesh(o.shape, std::max(1.0, size / 200.0), Standard_False, 0.5, Standard_False);
  }
}

std::string worked(const std::string& kind, const std::string& path, const json& o) {
  if (kind == "hello") return partsAnswer(Result<std::vector<geom::NamedShape>>(std::vector<geom::NamedShape>{}), json());  // lane base522
  if (kind == "dxf") {
    geom::DxfImportOptions options;
    options.unitlessScaleToMm = o.at("unitless"), options.allowPartial = o.at("partial"), options.groupByLayer = o.at("layers");
    geom::DxfImportReport report;
    const auto read = geom::apart::dxfHere(path, options, report);
    return partsAnswer(read, reportJson(report));
  }
  if (kind == "jww") {
    geom::JwwImportOptions options;
    options.allowPartial = o.at("partial"), options.groupByLayer = o.at("layers");
    geom::JwwImportReport report;
    const auto read = geom::apart::jwwHere(path, options, report);
    return partsAnswer(read, reportJson(report));
  }
  if (kind == "3dm") {
    geom::Import3dmReport report;
    const auto read = geom::apart::rhinoHere(path, report);
    return partsAnswer(read, reportJson(report));
  }
  if (kind == "dae") {
    geom::ColladaReport report;
    const auto read = geom::apart::colladaHere(path, report);
    return partsAnswer(read, reportJson(report));
  }
  if (kind == "step" || kind == "iges") {
    std::string missing;
    const auto read = kind == "step" ? geom::apart::stepHere(path, missing) : geom::apart::igesHere(path, missing);
    return partsAnswer(read, json(missing));
  }
  using Parts = Result<std::vector<geom::NamedShape>>;
  if (kind == "brep") {
    const auto read = geom::apart::brepHere(path);
    return partsAnswer(read ? Parts(std::vector<geom::NamedShape>{{*read, "", std::nullopt, {}}}) : Parts::failure(read.error()), json());
  }
  if (kind == "sbr") {
    doc::Document document;
    std::vector<std::string> warnings;
    Status opened = doc::loadDocument(document, path, &warnings, o.at("regenerate").get<bool>());
    if (opened && o.at("shown").get<bool>()) {
      tryOut(document);
      // Opened, and then not to be saved (a place of 1e300 mm): the work done in it would be lost.
      doc::Document again;
      if (const Status kept = doc::deserializeDocument(doc::serializeDocument(document), again, nullptr, false); !kept)
        opened = Status::failure(refusedFile(path, "中身が壊れていて、開いても保存できません（" + kept.message() + "）"));
    }
    return partsAnswer(opened ? Parts(std::vector<geom::NamedShape>{}) : Parts::failure(opened.message()), json());
  }
  return {};
}
}  // namespace

void setReadWorker(const std::string& path) {
  std::lock_guard<std::mutex> lock(gLock);
  gWorker = path;
}

std::string readWorker() {
  {
    std::lock_guard<std::mutex> lock(gLock);
    if (gWorker) return *gWorker;
  }
  if (const char* given = std::getenv("SBR_READ_WORKER")) return given;
  static const std::string beside = besideThisProgram();
  return beside;
}

ReadWorkerTrouble readWorkerTrouble() { return gTrouble; }

std::string readWorkerTroubleWords() {
  const std::string means = "そのため、ファイルは本体の中で読みました。読んだ結果は同じです。ただ、壊れたファイルだと SketchBRep ごと終わる事があるので、外からもらったファイルを読む前に、作業を保存しておきます。\n\n";
  switch (gTrouble.load()) {
    case ReadWorkerTrouble::None: break;
    case ReadWorkerTrouble::Missing:
      return "ファイルを本体と分けて読むためのプログラム（sbr_cli.exe）が、SketchBRep.exe と同じフォルダにありません。" + means +
             "直し方：配布の ZIP を全部展開し直します。ウイルス対策ソフトの「検疫」に sbr_cli.exe が入っていないかも見ます。";
    case ReadWorkerTrouble::NotStarted:
    case ReadWorkerTrouble::Stopped:
      return "ファイルを本体と分けて読むためのプログラム（sbr_cli.exe）を動かせませんでした。ウイルス対策ソフトや会社の PC の決まりで止められたか、そばの DLL が足りません。" + means +
             "直し方：ウイルス対策ソフトの記録に sbr_cli.exe が出ていないか見ます（会社の PC なら管理する人に聞きます）。出ていなければ、配布の ZIP を全部展開し直します。";
  }
  return {};
}

int runReadJob(const std::string& requestFile, const std::string& answerFile) {
  gIsWorker = true;
#ifdef _WIN32
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);  // no window of Windows' own when it breaks
#else
#ifdef __linux__
  prctl(PR_SET_PDEATHSIG, SIGKILL);  // ended with the program that asked
#endif
  const rlimit noCore{0, 0};
  setrlimit(RLIMIT_CORE, &noCore);
#endif
  const json request = json::parse(textOf(fs::u8path(requestFile)), nullptr, false);
  if (!request.is_object()) return 2;
  std::string answer;
  try {
#if !defined(_WIN32) && !defined(SBR_SANITIZED)
    const rlim_t most = static_cast<rlim_t>(request.at("megabytes").get<std::uint64_t>()) << 20;
    const rlimit memory{most, most};
    setrlimit(RLIMIT_DATA, &memory);
#endif
    answer = worked(request.at("kind").get<std::string>(), request.at("path").get<std::string>(), request.at("options"));
  } catch (const Standard_Failure&) {
    return 3;
  } catch (const std::exception&) {  // no memory left among them
    return 3;
  }
  if (answer.empty()) return 2;
  return put(fs::u8path(answerFile), answer) ? 0 : 4;
}

namespace geom::apart {

Room roomFor(std::uintmax_t bytes, int patience) {
  const std::uint64_t megabytes = bytes >> 20;
  Room room;
  room.seconds = 8 + static_cast<int>(static_cast<double>(bytes) / (1 << 20) * 10.0 * patience);
  room.megabytes = std::min<std::uint64_t>(768 + 24 * megabytes, 8192);
#ifdef SBR_SANITIZED
  room.seconds *= 6;
#endif
  return room;
}

std::optional<Result<std::vector<NamedShape>>> dxf(const std::string& path, const DxfImportOptions& o, DxfImportReport& report) {
  return askParts<NamedShape>("dxf", path, {{"unitless", o.unitlessScaleToMm}, {"partial", o.allowPartial}, {"layers", o.groupByLayer}}, report);
}
std::optional<Result<std::vector<NamedShape>>> jww(const std::string& path, const JwwImportOptions& o, JwwImportReport& report) {
  return askParts<NamedShape>("jww", path, {{"partial", o.allowPartial}, {"layers", o.groupByLayer}}, report);
}
std::optional<Result<std::vector<NamedShape>>> rhino(const std::string& path, Import3dmReport& report) {
  return askParts<NamedShape>("3dm", path, json::object(), report);
}
std::optional<Result<std::vector<NamedShape>>> step(const std::string& path, std::string& missing) {
  return askParts<NamedShape>("step", path, json::object(), missing);
}
std::optional<Result<std::vector<NamedShape>>> iges(const std::string& path, std::string& missing) {
  return askParts<NamedShape>("iges", path, json::object(), missing);
}
std::optional<Result<TopoDS_Shape>> brep(const std::string& path) {
  NoReport none;
  const auto read = askParts<NamedShape>("brep", path, json::object(), none);
  if (!read) return std::nullopt;
  if (!*read) return Result<TopoDS_Shape>::failure(read->error());
  if ((*read)->empty()) return Result<TopoDS_Shape>::failure(refusedFile(path, "形がありません"));
  return (*read)->front().shape;
}
std::optional<Result<std::vector<ColladaPart>>> collada(const std::string& path, ColladaReport& report) {
  return askParts<ColladaPart>("dae", path, json::object(), report, 12);
}

std::vector<NamedShape> byLayer(const std::vector<NamedShape>& parts) {
  BRep_Builder builder;
  std::map<std::string, TopoDS_Compound> layers;
  for (const NamedShape& part : parts) {
    const auto [it, fresh] = layers.try_emplace(part.layer);
    if (fresh) builder.MakeCompound(it->second);
    builder.Add(it->second, part.shape);
  }
  std::vector<NamedShape> out;
  for (const auto& [layer, shape] : layers) out.push_back({shape, layer, std::nullopt, layer});
  return out;
}

std::string missingOf(const std::vector<NamedShape>& parts, std::size_t facesSaid, std::size_t solidsSaid) {
  // Each once, however often it is placed.
  const auto count = [&](TopAbs_ShapeEnum kind) {
    std::set<const void*> all;
    for (const NamedShape& p : parts)
      for (TopExp_Explorer e(p.shape, kind); e.More(); e.Next()) all.insert(e.Current().TShape().get());
    return all.size();
  };
  std::string out;
  const auto tell = [&](const char* what, std::size_t said, std::size_t came) {
    if (came < said) out += std::string(out.empty() ? "" : "、") + what + " " + std::to_string(said) + " のうち " + std::to_string(said - came);
  };
  tell("立体", solidsSaid, count(TopAbs_SOLID));
  tell("面", facesSaid, count(TopAbs_FACE));
  return out.empty() ? out : "ファイルにある" + out + " が読めませんでした（穴や欠けが無いか確かめます）";
}

Status projectOpens(const std::string& path, bool regenerate, bool shown) {
  NoReport none;
  const auto read = askParts<NamedShape>("sbr", path, {{"regenerate", regenerate}, {"shown", shown}}, none, shown ? 1 : 6);
  return !read || *read ? Status::success() : Status::failure(read->error());
}

}  // namespace geom::apart
}  // namespace sbr
