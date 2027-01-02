// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): see DrawHiddenJobs.h.
#include "DrawHiddenJobs.h"
#include "DrawTogether.h"  // lane drawspeed1

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <thread>
#include <sstream>
#include <string>
#include <vector>

#include <BinTools.hxx>
#include <Standard_Failure.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

#include "sbr/KeptThread.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw {

namespace {
std::mutex gWorkerLock;
std::optional<std::string> gWorker;  // set by setHiddenLineWorker ("" : none)

constexpr std::uint32_t kLinesMagic = 0x4c524c48;  // "HLRL"
constexpr std::uint32_t kCutsMagic = 0x53545543;   // "CUTS"
constexpr std::uint32_t kVersion = 2;

template <class T>
void put(std::ostream& o, const T& v) {
  o.write(reinterpret_cast<const char*>(&v), sizeof v);
}
template <class T>
bool get(std::istream& i, T& v) {
  return static_cast<bool>(i.read(reinterpret_cast<char*>(&v), sizeof v));
}
void putPoint(std::ostream& o, const gp_Pnt& p) {
  put(o, p.X()), put(o, p.Y()), put(o, p.Z());
}
void putDir(std::ostream& o, const gp_Dir& d) {
  put(o, d.X()), put(o, d.Y()), put(o, d.Z());
}
bool getXYZ(std::istream& i, double (&v)[3]) { return get(i, v[0]) && get(i, v[1]) && get(i, v[2]); }

// The items the hidden lines are (Drawing.cpp, addLocalEdge): lines, arcs and polylines, with their pen. Every field
// those set, every bit; the others are left as an Item has them.
void putItems(std::ostream& o, const std::vector<Item>& items) {
  put(o, static_cast<std::uint64_t>(items.size()));
  for (const Item& it : items) {
    put(o, static_cast<std::int32_t>(it.kind));
    put(o, static_cast<std::int32_t>(it.pen));
    put(o, static_cast<std::uint64_t>(it.points.size()));
    for (const gp_Pnt2d& p : it.points) put(o, p.X()), put(o, p.Y());
    put(o, it.centre.X()), put(o, it.centre.Y());
    put(o, it.radius), put(o, it.start), put(o, it.sweep);
  }
}
bool getItems(std::istream& i, std::vector<Item>& items) {
  std::uint64_t n = 0;
  if (!get(i, n) || n > (1ull << 32)) return false;
  items.resize(static_cast<std::size_t>(n));
  for (Item& it : items) {
    std::int32_t kind = 0, pen = 0;
    std::uint64_t points = 0;
    if (!get(i, kind) || !get(i, pen) || !get(i, points) || points > (1ull << 32)) return false;
    it.kind = static_cast<Item::Kind>(kind);
    it.pen = static_cast<Pen>(pen);
    it.points.resize(static_cast<std::size_t>(points));
    for (gp_Pnt2d& p : it.points) {
      double x = 0, y = 0;
      if (!get(i, x) || !get(i, y)) return false;
      p.SetCoord(x, y);
    }
    double cx = 0, cy = 0;
    if (!get(i, cx) || !get(i, cy) || !get(i, it.radius) || !get(i, it.start) || !get(i, it.sweep)) return false;
    it.centre.SetCoord(cx, cy);
  }
  return true;
}

std::string besideThisProgram() {
#ifdef _WIN32
  std::wstring path(32768, L'\0');
  const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
  if (n == 0 || n >= path.size()) return {};
  path.resize(n);
  const std::filesystem::path worker = std::filesystem::path(path).parent_path() / L"sbr_cli.exe";
#else
  std::error_code error;
  const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", error);
  if (error) return {};
  const std::filesystem::path worker = self.parent_path() / "sbr_cli";
#endif
  std::error_code error2;
  return std::filesystem::is_regular_file(worker, error2) ? worker.u8string() : std::string();
}
}  // namespace

void setHiddenLineWorker(const std::string& path) {
  std::lock_guard<std::mutex> lock(gWorkerLock);
  gWorker = path;
}

namespace detail {

std::string hiddenLineWorker() {
  {
    std::lock_guard<std::mutex> lock(gWorkerLock);
    if (gWorker) return *gWorker;
  }
  if (const char* given = std::getenv("SBR_HLR_WORKER")) return given;
  static const std::string beside = besideThisProgram();
  return beside;
}

std::string bodiesOf(const TopoDS_Compound& seen) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  BinTools::Write(seen, o, false, false, BinTools_FormatVersion_CURRENT);
  return o.str();
}

std::string bytesOf(const HiddenJob& job) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  put(o, kHiddenJob), put(o, kVersion);
  putPoint(o, job.axes.Location());
  putDir(o, job.axes.Direction());
  putDir(o, job.axes.XDirection());
  put(o, job.deflection);
  put(o, static_cast<std::uint8_t>(job.hidden ? 1 : 0));
  put(o, static_cast<std::uint64_t>(job.bodies.size()));
  o.write(job.bodies.data(), static_cast<std::streamsize>(job.bodies.size()));
  return o.str();
}

std::optional<HiddenJob> hiddenJobOf(const std::string& bytes) {
  std::istringstream i(bytes, std::ios::in | std::ios::binary);
  HiddenJob job;
  std::uint32_t magic = 0, version = 0;
  if (!get(i, magic) || !get(i, version) || magic != kHiddenJob || version != kVersion) return std::nullopt;
  double at[3], n[3], x[3];
  std::uint8_t hidden = 0;
  if (!getXYZ(i, at) || !getXYZ(i, n) || !getXYZ(i, x) || !get(i, job.deflection) || !get(i, hidden)) return std::nullopt;
  job.axes = gp_Ax2(gp_Pnt(at[0], at[1], at[2]), gp_Dir(n[0], n[1], n[2]), gp_Dir(x[0], x[1], x[2]));
  job.hidden = hidden != 0;
  std::uint64_t size = 0;
  if (!get(i, size) || size > bytes.size()) return std::nullopt;
  job.bodies.resize(static_cast<std::size_t>(size));
  if (!i.read(job.bodies.data(), static_cast<std::streamsize>(size))) return std::nullopt;
  return job;
}

namespace {
std::string bytesOf(const memo::HiddenLines& lines) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  put(o, kLinesMagic), put(o, kVersion);
  putItems(o, lines.visible);
  putItems(o, lines.hidden);
  put(o, kLinesMagic);  // the end: an answer cut short is not read
  return o.str();
}
}  // namespace

std::optional<memo::HiddenLines> hiddenLinesIn(const std::string& answer) {
  std::istringstream i(answer, std::ios::in | std::ios::binary);
  std::uint32_t magic = 0, version = 0, end = 0;
  if (!get(i, magic) || !get(i, version) || magic != kLinesMagic || version != kVersion) return std::nullopt;
  memo::HiddenLines out;
  if (!getItems(i, out.visible) || !getItems(i, out.hidden) || !get(i, end) || end != kLinesMagic) return std::nullopt;
  return out;
}

// --- lane perf5: the bodies cut ---

std::string shapeBytes(const TopoDS_Shape& shape) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  BinTools::Write(shape, o, false, false, BinTools_FormatVersion_CURRENT);
  return o.str();
}

TopoDS_Shape shapeOf(const std::string& bytes) {
  TopoDS_Shape shape;
  std::istringstream i(bytes, std::ios::in | std::ios::binary);
  BinTools::Read(shape, i);
  return shape;
}

std::string cutJob(const CutPlane& plane, const std::vector<std::string>& bodies) {
  Packer o;
  o.raw(kCutJob), o.raw(kVersion);
  o.raw(plane.frame), o.raw(plane.deflection), o.raw(plane.boxOrigin), o.raw(plane.big), o.raw(plane.keepDepth);
  o.raw(static_cast<std::uint64_t>(bodies.size()));
  for (const std::string& b : bodies) o.text(b);
  return o.take();
}

namespace {
std::string cutsWorkedOut(const std::string& job) {
  Unpacker i(job);
  std::uint32_t magic = 0, version = 0;
  CutPlane plane;
  std::uint64_t n = 0;
  if (!i.raw(magic) || !i.raw(version) || version != kVersion || !i.raw(plane.frame) || !i.raw(plane.deflection) ||
      !i.raw(plane.boxOrigin) || !i.raw(plane.big) || !i.raw(plane.keepDepth) || !i.raw(n))
    return {};
  std::ostringstream o(std::ios::out | std::ios::binary);
  put(o, kCutsMagic), put(o, n);
  for (std::uint64_t k = 0; k < n; ++k) {
    std::string body;
    if (!i.text(body)) return {};
    BodyCut cut;
    try {
      cut = cutOf(body, plane);
    } catch (const Standard_Failure&) {
      cut = {};  // the view cuts it itself, and writes the note it writes for it
    }
    put(o, static_cast<std::uint8_t>(cut.made)), put(o, static_cast<std::uint8_t>(cut.sectionDone));
    putItems(o, cut.lines);
    put(o, static_cast<std::uint8_t>(cut.part.done));
    const std::string part = cut.part.done ? shapeBytes(cut.part.shape) : std::string();
    put(o, static_cast<std::uint64_t>(part.size()));
    o.write(part.data(), static_cast<std::streamsize>(part.size()));
  }
  put(o, kCutsMagic);
  return o.str();
}
}  // namespace

std::vector<BodyCut> cutsIn(const std::string& answer) {
  std::istringstream i(answer, std::ios::in | std::ios::binary);
  std::uint32_t magic = 0, end = 0;
  std::uint64_t n = 0;
  if (!get(i, magic) || magic != kCutsMagic || !get(i, n) || n > answer.size()) return {};
  std::vector<BodyCut> out(static_cast<std::size_t>(n));
  for (BodyCut& cut : out) {
    std::uint8_t made = 0, section = 0, part = 0;
    std::uint64_t size = 0;
    if (!get(i, made) || !get(i, section) || !getItems(i, cut.lines) || !get(i, part) || !get(i, size) || size > answer.size()) return {};
    std::string bytes(static_cast<std::size_t>(size), '\0');
    if (size > 0 && !i.read(bytes.data(), static_cast<std::streamsize>(size))) return {};
    cut.made = made != 0, cut.sectionDone = section != 0, cut.part.done = part != 0;
    if (cut.part.done) cut.part.shape = shapeOf(bytes);
  }
  if (!get(i, end) || end != kCutsMagic) return {};
  return out;
}

std::string workedOut(const std::string& job) {
  std::uint32_t kind = 0;
  if (!Unpacker(job).raw(kind)) return {};
  try {
    switch (kind) {
      case kHiddenJob:
        if (const auto hidden = hiddenJobOf(job)) return bytesOf(hiddenLinesOf(*hidden));
        return {};
      case kCutJob: return cutsWorkedOut(job);
      case kHeightJob: return heightJobWorkedOut(job);
      default: return {};
    }
  } catch (...) {
    return {};
  }
}

unsigned long processId() {
#ifdef _WIN32
  return GetCurrentProcessId();
#else
  return static_cast<unsigned long>(getpid());
#endif
}

// --- the pool of workers -----------------------------------------------------------------------------------------------

namespace {

bool writeFile(const std::filesystem::path& path, const std::string& bytes) {
  std::ofstream o(path, std::ios::binary);
  return o && o.write(bytes.data(), static_cast<std::streamsize>(bytes.size())) && o.flush();
}
std::string readFile(const std::filesystem::path& path) {
  std::error_code error;
  const auto size = std::filesystem::file_size(path, error);
  std::ifstream i(path, std::ios::binary);
  if (error || !i) return {};
  std::string bytes(static_cast<std::size_t>(size), '\0');
  return i.read(bytes.data(), static_cast<std::streamsize>(size)) ? bytes : std::string();
}

// One worker process and the two ends of its pipes this process keeps (its input, its output).
class WorkerProcess {
 public:
  WorkerProcess(const std::string& worker) {
#ifdef _WIN32
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE childIn = nullptr, childOut = nullptr;
    if (!CreatePipe(&childIn, &toChild_, &inherit, 0)) return;
    if (!CreatePipe(&fromChild_, &childOut, &inherit, 0)) {
      CloseHandle(childIn), CloseHandle(toChild_), toChild_ = nullptr;
      return;
    }
    SetHandleInformation(toChild_, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(fromChild_, HANDLE_FLAG_INHERIT, 0);
    // Only the child's two ends go to it (not any other handle this program has open to be inherited).
    HANDLE handles[2] = {childIn, childOut};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<unsigned char> list(size);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
    bool ok = InitializeProcThreadAttributeList(attributes, 1, 0, &size) &&
              UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof handles, nullptr, nullptr);
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof startup;
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = childIn;
    startup.StartupInfo.hStdOutput = childOut;
    startup.StartupInfo.hStdError = childOut;
    startup.lpAttributeList = attributes;
    std::wstring command = L"\"" + std::filesystem::u8path(worker).wstring() + L"\" --hlr-worker";
    PROCESS_INFORMATION process{};
    ok = ok && CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE,
                              CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT,
                              nullptr, nullptr, &startup.StartupInfo, &process);
    DeleteProcThreadAttributeList(attributes);
    CloseHandle(childIn);
    CloseHandle(childOut);
    if (!ok) {
      close();
      return;
    }
    // Ended with this program, however it ends.
    static HANDLE jobObject = [] {
      HANDLE j = CreateJobObjectW(nullptr, nullptr);
      if (j) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(j, JobObjectExtendedLimitInformation, &limits, sizeof limits);
      }
      return j;
    }();
    if (jobObject) AssignProcessToJobObject(jobObject, process.hProcess);
    ResumeThread(process.hThread);
    CloseHandle(process.hThread);
    process_ = process.hProcess;
#else
    int in[2], out[2];
    if (pipe2(in, O_CLOEXEC) != 0) return;
    if (pipe2(out, O_CLOEXEC) != 0) {
      ::close(in[0]), ::close(in[1]);
      return;
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, in[0], 0);
    posix_spawn_file_actions_adddup2(&actions, out[1], 1);
    posix_spawn_file_actions_adddup2(&actions, out[1], 2);
    std::vector<std::string> args = {worker, "--hlr-worker"};
    std::vector<char*> argv;
    for (std::string& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    const bool ok = posix_spawn(&pid_, worker.c_str(), &actions, nullptr, argv.data(), environ) == 0;
    posix_spawn_file_actions_destroy(&actions);
    ::close(in[0]);
    ::close(out[1]);
    toChild_ = in[1];
    fromChild_ = out[0];
    if (!ok) {
      pid_ = 0;
      close();
    }
#endif
  }
  ~WorkerProcess() { close(); }
  bool running() const {
#ifdef _WIN32
    return process_ != nullptr;
#else
    return pid_ > 0;
#endif
  }
  // One job: whether the worker answered 0 (its lines written to `out`).
  bool work(const std::string& in, const std::string& out) {
    if (!running()) return false;
    const std::string line = in + "\t" + out + "\n";
    if (!writeAll(line)) return failed();
    // Its answer: the line that starts "SBRHLR " (anything else it may have printed before is passed over).
    for (;;) {
      std::string got;
      if (!readLine(got)) return failed();
      if (got.rfind("SBRHLR ", 0) == 0) return got.substr(7) == "0";
    }
  }

 private:
  bool failed() {
    close();
    return false;
  }
  bool writeAll(const std::string& text) {
#ifdef _WIN32
    DWORD written = 0;
    return WriteFile(toChild_, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
#else
    // Lane codereview1: a worker that ended between two jobs: the write is an error here, not the SIGPIPE that ends the program.
    sigset_t pipe, before;
    sigemptyset(&pipe);
    sigaddset(&pipe, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipe, &before);
    std::size_t done = 0;
    bool ok = true, broken = false;
    while (ok && done < text.size()) {
      const ssize_t n = ::write(toChild_, text.data() + done, text.size() - done);
      if (n < 0 && errno == EINTR) continue;
      if (n <= 0) ok = false, broken = errno == EPIPE;
      else done += static_cast<std::size_t>(n);
    }
    if (broken && !sigismember(&before, SIGPIPE)) {  // the one this write left for this thread
      int got = 0;
      sigset_t waiting;
      if (sigpending(&waiting) == 0 && sigismember(&waiting, SIGPIPE)) sigwait(&pipe, &got);
    }
    pthread_sigmask(SIG_SETMASK, &before, nullptr);
    return ok;
#endif
  }
  bool readLine(std::string& line) {
    for (;;) {
      if (const auto at = buffer_.find('\n'); at != std::string::npos) {
        line = buffer_.substr(0, at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        buffer_.erase(0, at + 1);
        return true;
      }
      char chunk[4096];
#ifdef _WIN32
      DWORD n = 0;
      if (!ReadFile(fromChild_, chunk, sizeof chunk, &n, nullptr) || n == 0) return false;
#else
      const ssize_t n = ::read(fromChild_, chunk, sizeof chunk);
      if (n < 0 && errno == EINTR) continue;
      if (n <= 0) return false;
#endif
      buffer_.append(chunk, static_cast<std::size_t>(n));
    }
  }
  void close() {
#ifdef _WIN32
    if (toChild_) CloseHandle(toChild_), toChild_ = nullptr;  // the worker reads the end of its input and ends
    if (process_) {
      if (WaitForSingleObject(process_, 5000) != WAIT_OBJECT_0) TerminateProcess(process_, 1);
      CloseHandle(process_), process_ = nullptr;
    }
    if (fromChild_) CloseHandle(fromChild_), fromChild_ = nullptr;
#else
    if (toChild_ >= 0) ::close(toChild_), toChild_ = -1;
    if (pid_ > 0) {
      int status = 0;
      while (waitpid(pid_, &status, 0) < 0 && errno == EINTR) {
      }
      pid_ = 0;
    }
    if (fromChild_ >= 0) ::close(fromChild_), fromChild_ = -1;
#endif
  }
#ifdef _WIN32
  HANDLE toChild_ = nullptr, fromChild_ = nullptr, process_ = nullptr;
#else
  int toChild_ = -1, fromChild_ = -1;
  pid_t pid_ = 0;
#endif
  std::string buffer_;
};

}  // namespace

struct WorkerPool::Task {
  std::string job, answer;
  bool begun = false, done = false;
};

struct WorkerPool::Impl {
  std::string worker;
  std::mutex lock;
  std::condition_variable wake;
  std::deque<Ticket> first, tasks;
  std::condition_variable answered;
  bool closing = false;
  std::vector<KeptThread> runners;
  int serial = 0;
  std::size_t answers = 0;  // lane drawspeed1

  std::filesystem::path folder;

  void run() {
    std::unique_ptr<WorkerProcess> process;
    for (;;) {
      Ticket task;
      int n = 0;
      {
        std::unique_lock<std::mutex> l(lock);
        wake.wait(l, [&] { return closing || !first.empty() || !tasks.empty(); });
        if (closing) return;
        auto& from = first.empty() ? tasks : first;
        task = std::move(from.front());
        from.pop_front();
        task->begun = true;
        n = ++serial;
      }
      if (!process) process = std::make_unique<WorkerProcess>(worker);
      const std::filesystem::path in = folder / ("job" + std::to_string(n) + ".bin"), out = folder / ("answer" + std::to_string(n) + ".bin");
      std::string answer;
      if (writeFile(in, task->job)) {
        std::string().swap(task->job);  // on the disk now: not held twice while it is worked out
        if (process->work(in.u8string(), out.u8string())) answer = readFile(out);
        if (answer.empty()) task->job = readFile(in);  // worked out by who waits for it
      }
      if (!process->running()) process.reset();  // a worker that failed is not given more (the next starts anew)
      std::error_code error;
      std::filesystem::remove(in, error);
      std::filesystem::remove(out, error);
      {
        std::lock_guard<std::mutex> l(lock);
        task->answer = std::move(answer);
        task->done = true;
        ++answers;
      }
      answered.notify_all();
    }
  }
};

WorkerPool::WorkerPool(std::string worker, int count) : impl_(std::make_unique<Impl>()) {
  impl_->worker = std::move(worker);
  static std::atomic<unsigned> serial{0};
  std::error_code error;
  const auto base = std::filesystem::temp_directory_path(error);
  if (error || impl_->worker.empty() || count < 1) return;
  const auto folder = base / ("sbr-hlr-" + std::to_string(processId()) + "-" + std::to_string(++serial));
  std::filesystem::create_directories(folder, error);
  if (error) return;
  folder_ = folder.u8string();
  impl_->folder = folder;
  for (int k = 0; k < count; ++k) impl_->runners.emplace_back([this] { impl_->run(); });
}

WorkerPool::~WorkerPool() {
  {
    std::lock_guard<std::mutex> l(impl_->lock);
    impl_->closing = true;
  }
  impl_->wake.notify_all();
  for (KeptThread& t : impl_->runners) t.join();
  if (!folder_.empty()) {
    std::error_code error;
    std::filesystem::remove_all(std::filesystem::u8path(folder_), error);
  }
}

WorkerPool::Ticket WorkerPool::submit(std::string job, bool first) {
  auto task = std::make_shared<Task>();
  task->job = std::move(job);
  {
    std::lock_guard<std::mutex> l(impl_->lock);
    (first ? impl_->first : impl_->tasks).push_back(task);
  }
  impl_->wake.notify_one();
  return task;
}

std::string WorkerPool::answer(const Ticket& task) {
  {
    std::unique_lock<std::mutex> l(impl_->lock);
    if (!task->begun) {  // no worker has it yet: out of the line, and worked out here
      for (auto* line : {&impl_->first, &impl_->tasks}) line->erase(std::remove(line->begin(), line->end(), task), line->end());
      task->begun = true;
    } else {
      impl_->answered.wait(l, [&] { return task->done; });
      if (!task->answer.empty()) return std::move(task->answer);
    }
  }
  return workedOut(task->job);
}

bool WorkerPool::answered(const Ticket& task) {
  std::lock_guard<std::mutex> l(impl_->lock);
  return task->done;
}
std::size_t WorkerPool::inLine() {
  std::lock_guard<std::mutex> l(impl_->lock);
  return impl_->first.size() + impl_->tasks.size();
}
std::size_t WorkerPool::answers() {
  std::lock_guard<std::mutex> l(impl_->lock);
  return impl_->answers;
}
void WorkerPool::help(std::size_t seen) {
  Ticket task;
  {
    std::unique_lock<std::mutex> l(impl_->lock);
    if (impl_->answers != seen) return;
    std::deque<Ticket>* line = nullptr;
    std::deque<Ticket>::iterator at;
    for (auto* some : {&impl_->first, &impl_->tasks})
      for (auto it = some->begin(); it != some->end(); ++it)
        if (!line || (*it)->job.size() < (*at)->job.size()) line = some, at = it;
    if (!line) {
      impl_->answered.wait(l, [&] { return impl_->answers != seen; });
      return;
    }
    task = *at;
    line->erase(at);
    task->begun = true;
  }
  std::string answer = workedOut(task->job);
  std::lock_guard<std::mutex> l(impl_->lock);
  task->answer = std::move(answer);
  task->done = true;
  ++impl_->answers;
}

std::string WorkerPool::jobOf(const Ticket& task) { return std::move(task->job); }

WorkerPool* workersOf(memo::Store& store) {
  const int threads = drawingThreads();
  if (threads <= 1) return nullptr;
  if (!store.workers) {
    const std::string worker = hiddenLineWorker();
    if (worker.empty()) return nullptr;
    store.workers = std::make_shared<WorkerPool>(worker, threads - 1);
  }
  return store.workers->usable() ? store.workers.get() : nullptr;
}

std::vector<std::string> workedOutAll(WorkerPool* workers, std::vector<std::string> jobs) {
  std::vector<std::string> answers(jobs.size());
  if (stepOf(workers)) {  // lane drawspeed1: a step of the set: the others go on meanwhile
    std::vector<WorkerPool::Ticket> tickets;
    for (std::string& job : jobs) tickets.push_back(workers->submit(std::move(job), true));
    for (std::size_t k = 0; k < tickets.size(); ++k) answers[k] = answerInTurn(*workers, tickets[k]);
    return answers;
  }
  if (!workers || jobs.size() < 2) {
    for (std::size_t k = 0; k < jobs.size(); ++k) {
      answers[k] = workedOut(jobs[k]);
      std::string().swap(jobs[k]);
    }
    return answers;
  }
  std::vector<WorkerPool::Ticket> tickets;
  for (std::string& job : jobs) tickets.push_back(workers->submit(std::move(job), true));
  for (std::size_t k = tickets.size(); k-- > 0;) {  // from the end: the workers begin at the front
    answers[k] = workers->answer(tickets[k]);
    tickets[k].reset();
  }
  return answers;
}

}  // namespace detail

int runHiddenLineWorkerLoop() {
  std::string line;
  while (std::getline(std::cin, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const auto tab = line.find('\t');
    const int code = tab == std::string::npos ? 1 : runHiddenLineJob(line.substr(0, tab), line.substr(tab + 1));
    std::cout << "\nSBRHLR " << code << "\n" << std::flush;
  }
  return 0;
}

int runHiddenLineJob(const std::string& in, const std::string& out) {
  const std::string job = detail::readFile(std::filesystem::u8path(in));
  if (job.empty()) return 2;
  const std::string answer = detail::workedOut(job);
  if (answer.empty()) return 4;  // the view works it out itself, and writes the note it writes for it
  return detail::writeFile(std::filesystem::u8path(out), answer) ? 0 : 3;
}

}  // namespace sbr::draw
