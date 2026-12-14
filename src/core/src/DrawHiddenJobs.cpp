// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): see DrawHiddenJobs.h.
#include "DrawHiddenJobs.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <future>
#include <iostream>
#include <mutex>
#include <thread>
#include <sstream>
#include <string>
#include <vector>

#include <BinTools.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

#include "sbr/draw/Drawing.h"

namespace sbr::draw {

namespace {
std::mutex gWorkerLock;
std::optional<std::string> gWorker;  // set by setHiddenLineWorker ("" : none)

constexpr std::uint32_t kJobMagic = 0x4a524c48;    // "HLRJ"
constexpr std::uint32_t kLinesMagic = 0x4c524c48;  // "HLRL"
constexpr std::uint32_t kVersion = 1;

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

bool writeHiddenJob(const HiddenJob& job, const std::string& path) {
  std::ofstream o(std::filesystem::u8path(path), std::ios::binary);
  if (!o) return false;
  put(o, kJobMagic), put(o, kVersion);
  putPoint(o, job.axes.Location());
  putDir(o, job.axes.Direction());
  putDir(o, job.axes.XDirection());
  put(o, job.deflection);
  put(o, static_cast<std::uint8_t>(job.hidden ? 1 : 0));
  put(o, static_cast<std::uint64_t>(job.bodies.size()));
  o.write(job.bodies.data(), static_cast<std::streamsize>(job.bodies.size()));
  return static_cast<bool>(o.flush());
}

bool readHiddenJob(const std::string& path, HiddenJob& job) {
  std::ifstream i(std::filesystem::u8path(path), std::ios::binary);
  std::uint32_t magic = 0, version = 0;
  if (!i || !get(i, magic) || !get(i, version) || magic != kJobMagic || version != kVersion) return false;
  double at[3], n[3], x[3];
  std::uint8_t hidden = 0;
  if (!getXYZ(i, at) || !getXYZ(i, n) || !getXYZ(i, x) || !get(i, job.deflection) || !get(i, hidden)) return false;
  job.axes = gp_Ax2(gp_Pnt(at[0], at[1], at[2]), gp_Dir(n[0], n[1], n[2]), gp_Dir(x[0], x[1], x[2]));
  job.hidden = hidden != 0;
  std::uint64_t size = 0;
  if (!get(i, size) || size > (1ull << 40)) return false;
  job.bodies.resize(static_cast<std::size_t>(size));
  return static_cast<bool>(i.read(job.bodies.data(), static_cast<std::streamsize>(size)));
}

bool writeHiddenLines(const memo::HiddenLines& lines, const std::string& path) {
  std::ofstream o(std::filesystem::u8path(path), std::ios::binary);
  if (!o) return false;
  put(o, kLinesMagic), put(o, kVersion);
  putItems(o, lines.visible);
  putItems(o, lines.hidden);
  put(o, kLinesMagic);  // the end: a file cut short is not read
  return static_cast<bool>(o.flush());
}

std::optional<memo::HiddenLines> readHiddenLines(const std::string& path) {
  std::ifstream i(std::filesystem::u8path(path), std::ios::binary);
  std::uint32_t magic = 0, version = 0, end = 0;
  if (!i || !get(i, magic) || !get(i, version) || magic != kLinesMagic || version != kVersion) return std::nullopt;
  memo::HiddenLines out;
  if (!getItems(i, out.visible) || !getItems(i, out.hidden) || !get(i, end) || end != kLinesMagic) return std::nullopt;
  return out;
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
    std::size_t done = 0;
    while (done < text.size()) {
      const ssize_t n = ::write(toChild_, text.data() + done, text.size() - done);
      if (n < 0 && errno == EINTR) continue;
      if (n <= 0) return false;
      done += static_cast<std::size_t>(n);
    }
    return true;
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

struct WorkerPool::Impl {
  std::string worker;
  std::mutex lock;
  std::condition_variable wake;
  struct Task {
    std::string in, out;
    std::promise<std::optional<memo::HiddenLines>> done;
  };
  std::deque<Task> tasks;
  bool closing = false;
  std::vector<std::thread> runners;
  int serial = 0;

  void run() {
    std::unique_ptr<WorkerProcess> process;
    for (;;) {
      Task task;
      {
        std::unique_lock<std::mutex> l(lock);
        wake.wait(l, [&] { return closing || !tasks.empty(); });
        if (tasks.empty()) return;
        task = std::move(tasks.front());
        tasks.pop_front();
      }
      if (!process) process = std::make_unique<WorkerProcess>(worker);
      std::optional<memo::HiddenLines> lines;
      if (process->work(task.in, task.out)) lines = readHiddenLines(task.out);
      if (!process->running()) process.reset();  // a worker that failed is not given more (the next starts anew)
      std::error_code error;
      std::filesystem::remove(std::filesystem::u8path(task.in), error);
      std::filesystem::remove(std::filesystem::u8path(task.out), error);
      task.done.set_value(std::move(lines));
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
  for (int k = 0; k < count; ++k) impl_->runners.emplace_back([this] { impl_->run(); });
}

WorkerPool::~WorkerPool() {
  {
    std::lock_guard<std::mutex> l(impl_->lock);
    impl_->closing = true;
  }
  impl_->wake.notify_all();
  for (std::thread& t : impl_->runners) t.join();
  if (!folder_.empty()) {
    std::error_code error;
    std::filesystem::remove_all(std::filesystem::u8path(folder_), error);
  }
}

std::shared_future<std::optional<memo::HiddenLines>> WorkerPool::submit(const HiddenJob& job) {
  Impl::Task task;
  std::shared_future<std::optional<memo::HiddenLines>> result = task.done.get_future().share();
  int n = 0;
  {
    std::lock_guard<std::mutex> l(impl_->lock);
    n = ++impl_->serial;
  }
  const std::filesystem::path folder = std::filesystem::u8path(folder_);
  task.in = (folder / ("job" + std::to_string(n) + ".bin")).u8string();
  task.out = (folder / ("lines" + std::to_string(n) + ".bin")).u8string();
  if (folder_.empty() || impl_->runners.empty() || !writeHiddenJob(job, task.in)) {
    task.done.set_value(std::nullopt);
    return result;
  }
  {
    std::lock_guard<std::mutex> l(impl_->lock);
    impl_->tasks.push_back(std::move(task));
  }
  impl_->wake.notify_one();
  return result;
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
  detail::HiddenJob job;
  if (!detail::readHiddenJob(in, job)) return 2;
  try {
    return detail::writeHiddenLines(detail::hiddenLinesOf(job), out) ? 0 : 3;
  } catch (...) {
    return 4;  // the view works it out itself, and writes the note it writes for it
  }
}

}  // namespace sbr::draw
