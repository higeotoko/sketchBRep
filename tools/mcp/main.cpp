// sbr_mcp — MCP server (stdio) that lets an AI client operate the running
// SketchBRep app. The app must have "AI 連携 > 外部 AI からの操作を許可" on;
// requests then go through the same commands, validation and undo as the GUI.
//
//   sbr_mcp [--no-launch]           forward to the running app (when it is not running and a
//                                   tool is called, it is started with AI access on; docs/244)
//   sbr_mcp --headless [--open f]   no app: work on an in-memory model

#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>

#include <chrono>
#include <cstdlib>
#include <thread>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#include <tlhelp32.h>
#else
#include <unistd.h>
#endif

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLocalSocket>
#include <QProcess>
#include <QThread>

#include <nlohmann/json.hpp>

#include "sbr/InputGuard.h"
#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"

namespace {

// docs/243: the server ends when the client that started it ends, even when the end of its input
// never arrives (on Windows a handle to the pipe can stay open in another process, and the server
// then held its files: the folder could not be updated until it was killed by hand).
void endWithParent() {
#ifdef _WIN32
  DWORD parent = 0;
  const DWORD self = GetCurrentProcessId();
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return;
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof(entry);
  for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
    if (entry.th32ProcessID == self) parent = entry.th32ParentProcessID;
  CloseHandle(snapshot);
  if (parent == 0) return;
  HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, parent);
  if (!process) return;  // already gone, or not ours to watch: the end of the input still ends us
  std::thread([process] {
    WaitForSingleObject(process, INFINITE);
    std::_Exit(0);
  }).detach();
#else
  const pid_t parent = getppid();
  if (parent <= 1) return;
  std::thread([parent] {
    while (getppid() == parent) std::this_thread::sleep_for(std::chrono::seconds(2));
    std::_Exit(0);
  }).detach();
#endif
}

std::string failure(const std::string& message) {
  return nlohmann::json{{"ok", false}, {"error", message}}.dump();
}

// docs/244: whether a SketchBRep app is running (then it is not started again).
bool appRunning() {
#ifdef _WIN32
  bool found = false;
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof(entry);
  // docs/412: only the SketchBRep next to this sbr_mcp counts. Another copy (a lane's build, an older
  // install) is a different program: with its own bridge name (SBR_AI_BRIDGE_NAME) both can run.
  const std::wstring mine =
      QDir::toNativeSeparators(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("SketchBRep.exe")))
          .toStdWString();
  for (BOOL more = Process32FirstW(snapshot, &entry); more && !found; more = Process32NextW(snapshot, &entry)) {
    if (_wcsicmp(entry.szExeFile, L"SketchBRep.exe") != 0) continue;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
    if (!process) {
      found = true;  // cannot tell where it is: count it, as before
      continue;
    }
    wchar_t path[MAX_PATH * 2] = {};
    DWORD size = static_cast<DWORD>(std::size(path));
    found = !QueryFullProcessImageNameW(process, 0, path, &size) || _wcsicmp(path, mine.c_str()) == 0;
    CloseHandle(process);
  }
  CloseHandle(snapshot);
  return found;
#else
  // Lane houses2: only the one next to this sbr_mcp counts (docs/412, as on Windows), and pgrep's answer (the process
  // number) is read here: it went out on this program's stdout, the MCP channel, as a line that is no message.
  QProcess pgrep;
  pgrep.start(QStringLiteral("pgrep"), {QStringLiteral("-x"), QStringLiteral("SketchBRep")});
  if (!pgrep.waitForFinished(5000)) return false;
  const QString mine = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("SketchBRep"));
  for (const QByteArray& pid : pgrep.readAllStandardOutput().split('\n')) {
    if (pid.trimmed().isEmpty()) continue;
    const QString exe = QFile::symLinkTarget(QStringLiteral("/proc/%1/exe").arg(QString::fromLatin1(pid.trimmed())));
    if (!exe.isEmpty() && QFileInfo(exe).canonicalFilePath() == QFileInfo(mine).canonicalFilePath()) return true;  // no target: ended, or another user's
  }
  return false;
#endif
}

// One request/response round trip over the app's local socket (one JSON per line).
class AppConnection {
 public:
  explicit AppConnection(bool launch) : launch_(launch) {}

  // `mayLaunch`: when the app is not running, start it (next to this program) with AI access on
  // and wait for it (docs/244). Not for the tool list the client asks for when it starts.
  // `waitMs`: how long to wait for the answer (docs/409: a whole drawing set of a larger house takes
  // about two minutes and the 120 s wait cut it off).
  std::string send(const std::string& request, bool mayLaunch, int waitMs = 120000) {
    if (socket_.state() != QLocalSocket::ConnectedState) {
      socket_.abort();
      socket_.connectToServer(QString::fromStdString(sbr::api::bridgeServerName()));
      if (!socket_.waitForConnected(2000)) {
        if (!mayLaunch || !launch_) {
          return failure("SketchBRep is not running, or AI access is off (menu: AI 連携 > 外部 AI からの操作を許可)");
        }
        if (appRunning()) {
          return failure("SketchBRep is running with AI access off: turn on AI 連携 > 外部 AI からの操作を許可 "
                         "(or close it, and the next request starts it with AI access on)");
        }
#ifdef _WIN32
        const QString exe = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("SketchBRep.exe"));
#else
        const QString exe = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("SketchBRep"));
#endif
        if (!QFileInfo::exists(exe)) return failure("SketchBRep is not running, and it is not next to sbr_mcp to start it");
        // Lane houses2: not with this program's stdout: it is the MCP channel, one JSON message a line, and what the
        // app or a library in it prints would come between the messages. It also kept the pipe open after sbr_mcp had ended.
        QProcess app;
        app.setProgram(exe);
        app.setArguments({QStringLiteral("--ai")});
        app.setWorkingDirectory(QCoreApplication::applicationDirPath());
        app.setStandardInputFile(QProcess::nullDevice());
        app.setStandardOutputFile(QProcess::nullDevice());
        if (!app.startDetached()) {
          return failure("SketchBRep could not be started");
        }
        QElapsedTimer waited;
        waited.start();
        bool connected = false;
        while (!connected && waited.elapsed() < 90000) {
          QThread::msleep(500);
          socket_.abort();
          socket_.connectToServer(QString::fromStdString(sbr::api::bridgeServerName()));
          connected = socket_.waitForConnected(1000);
        }
        if (!connected) return failure("SketchBRep was started but did not answer within 90 s");
      }
    }
    socket_.write(QByteArray::fromStdString(request) + '\n');
    socket_.flush();
    QByteArray line;
    while (!line.endsWith('\n')) {
      if (socket_.bytesAvailable() == 0 && !socket_.waitForReadyRead(waitMs)) {
        socket_.abort();
        return failure("no response from SketchBRep within " + std::to_string(waitMs / 1000) + " s");
      }
      line += socket_.readLine();
    }
    return line.trimmed().toStdString();
  }

 private:
  QLocalSocket socket_;
  bool launch_ = true;
};

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  QCoreApplication app(argc, argv);
  endWithParent();
  bool headless = false;
  bool noLaunch = false;  // docs/244: do not start the app when it is not running
  std::string openPath;
  // The arguments as UTF-8 (Qt reads them as Unicode on Windows): a Japanese --open path in the
  // ANSI code page is not UTF-8, which the core expects (docs/lanes/smallfix3.md).
  const QStringList args = QCoreApplication::arguments();
  const auto arg = [&args, argv](int i) {
    return i < args.size() ? args.at(i).toUtf8().toStdString() : std::string(argv[i]);
  };
  for (int i = 1; i < argc; ++i) {
    const std::string a = arg(i);
    if (a == "--headless") {
      headless = true;
    } else if (a == "--open" && i + 1 < argc) {
      openPath = arg(++i);
    } else if (a == "--no-launch") {
      noLaunch = true;
    } else {
      std::cerr << "usage: sbr_mcp [--no-launch] | sbr_mcp --headless [--open file.sbr]\n";
      return 2;
    }
  }

  sbr::api::McpServer::Backend backend;
  std::unique_ptr<sbr::doc::Modeler> modeler;
  std::unique_ptr<sbr::api::CommandApi> api;
  std::unique_ptr<AppConnection> connection;
  if (noLaunch && headless) noLaunch = false;  // nothing to start
  if (headless) {
    modeler = std::make_unique<sbr::doc::Modeler>();
    if (!openPath.empty()) {
      if (const auto status = modeler->load(openPath); !status) {
        std::cerr << "cannot open " << openPath << ": " << status.message() << "\n";
        return 1;
      }
    }
    api = std::make_unique<sbr::api::CommandApi>(*modeler);
    backend = [&api](const std::string& r) { return api->execute(r); };
  } else {
    connection = std::make_unique<AppConnection>(!noLaunch);
    // The client usually lists tools once at start-up, possibly before the
    // app runs: answer "describe" from the shared schema in that case.
    static sbr::doc::Modeler schemaModel;
    static sbr::api::CommandApi offline = [] {
      sbr::api::CommandApi a(schemaModel);  // docs/242: the app allows the file commands to the AI
      for (auto& e : sbr::api::CommandApi::appCommandSpecs()) {
        e.run = [](const std::string&) -> std::string { throw std::runtime_error("SketchBRep is not running"); };
        a.addExtension(std::move(e));
      }
      return a;
    }();
    backend = [&connection](const std::string& r) {
      const auto request = nlohmann::json::parse(r, nullptr, false);
      const auto command = request.value("command", std::string());
      const bool listing = command == "describe";
      // docs/409: the commands that lay out the whole drawing set (every sheet, and pictures for render)
      // grow with the house; give them 15 minutes instead of the usual 2. Example F: the intake review
      // takes about 54 s headless and the set about 124 s in the app, past 120 s with the app's drawing.
      const bool wholeSet = command == "render_drawing_set" || command == "export_drawing_set" ||
                            command == "check_drawing_set" || command == "permit_intake_review" ||
                            command == "drawing_labels" ||
                            // lane fix1: proposals are tried on copies of the model (the frame made again for each)
                            command == "propose_structure_fixes" || command == "apply_structure_fixes" ||
                            command == "site_fit_fixes" || command == "apply_site_fit_fix";  // lane sitefix1b
      const std::string response = connection->send(r, !listing, wholeSet ? 900000 : 120000);
      const auto parsed = nlohmann::json::parse(response, nullptr, false);
      if (request.value("command", std::string()) == "describe" && !parsed.value("ok", false)) {
        return offline.execute(r);
      }
      return response;
    };
  }

  // Lane sashmodel1: stdout carries the answers only; what the kernel says of its own (a STEP file written) goes to stderr.
  std::ostream answers(std::cout.rdbuf());
  struct Kept {
    std::streambuf* was = std::cout.rdbuf(std::cerr.rdbuf());
    ~Kept() { std::cout.rdbuf(was); }
  } kept;
  sbr::api::McpServer server(backend, headless ? "sketchbrep-headless" : "sketchbrep");
  std::string line;
  for (bool tooLong = false; sbr::lineWithin(std::cin, line, sbr::kMostRequestBytes, tooLong);) {
    if (tooLong) answers << sbr::api::tooLongRequest() << "\n" << std::flush;
    if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
    if (const auto response = server.handle(line)) answers << *response << "\n" << std::flush;
  }
  return 0;
}
