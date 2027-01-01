#include "sbr/InputGuard.h"  // lane importfuzz1
#include "AiBridge.h"
#include "McpHttpServer.h"

#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QScopedValueRollback>
#include <QTimer>

#include <nlohmann/json.hpp>

#include "ProgressDialog.h"
#include "sbr/api/McpServer.h"

namespace sbr::app {

AiBridge::AiBridge(doc::Modeler& modeler, std::vector<api::CommandApi::Extension> extensions, QObject* parent)
    : QObject(parent), api_(modeler, api::CommandApi::Options{/*allowFileCommands=*/false}) {
  for (auto& e : extensions) api_.addExtension(std::move(e));
}

AiBridge::~AiBridge() { setEnabled(false); }

void AiBridge::setHooks(std::function<void()> before, std::function<void()> after) {
  before_ = std::move(before);
  after_ = std::move(after);
}

QString AiBridge::serverName() const { return QString::fromStdString(api::bridgeServerName()); }

bool AiBridge::isEnabled() const { return server_ && server_->isListening(); }

bool AiBridge::setEnabled(bool enabled) {
  if(!enabled)stopChatGpt();
  if (enabled == isEnabled()) return true;
  if (!enabled) {
    server_.reset();  // closes the server and its connections
    clients_ = 0;
    emit clientCountChanged(0);
    return true;
  }
  server_ = std::make_unique<QLocalServer>();
  server_->setSocketOptions(QLocalServer::UserAccessOption);
  QLocalServer::removeServer(serverName());  // stale socket file after a crash (Unix)
  if (!server_->listen(serverName())) {
    lastError_ = server_->errorString();
    server_.reset();
    return false;
  }
  connect(server_.get(), &QLocalServer::newConnection, this, &AiBridge::onConnection);
  return true;
}

void AiBridge::setDebugMode(bool on) {
  debug_ = on;
  api_.setAllowFileCommands(on);
}

namespace {
// Whether the request (or a step of its batch) names a ui_* command.
bool namesUiCommand(const nlohmann::json& request) {
  if (!request.is_object()) return false;
  if (request.value("command", std::string()).rfind("ui_", 0) == 0) return true;  // docs/252: ui_view_* and ui_type too
  const auto args = request.value("args", nlohmann::json::object());
  if (args.is_object() && args.contains("commands") && args["commands"].is_array())
    for (const auto& step : args["commands"])
      if (namesUiCommand(step)) return true;
  return false;
}
}  // namespace

namespace {
// Lane worksafe1: each step that replaces the document, of the request itself or of its batch.
void eachReplacing(nlohmann::json& request, const std::function<void(nlohmann::json&)>& f) {
  if (!request.is_object() || !request.contains("command") || !request["command"].is_string()) return;
  const std::string name = request["command"].get<std::string>();
  if (name == "open" || name == "new_document") return f(request);
  if (name != "batch" || !request.contains("args") || !request["args"].is_object()) return;
  auto& args = request["args"];
  if (args.contains("commands") && args["commands"].is_array())
    for (auto& step : args["commands"]) eachReplacing(step, f);
}
}  // namespace

std::string AiBridge::executeRemote(const std::string& requestJson) {
  if (!jsonNestingWithin(requestJson, kMostCommandNesting)) return api_.execute(requestJson);  // (refused there, in words)
  const auto request = nlohmann::json::parse(requestJson, nullptr, false);
  if (api_.effectOf(requestJson) == api::CommandApi::Effect::ExternalIo || namesUiCommand(request))
    return nlohmann::json{{"ok", false},
                          {"error", "Files and the app's windows are for the AI on this PC only, not through the ChatGPT connection"}}
        .dump();
  return execute(requestJson);
}

bool AiBridge::startChatGpt() {
  if(!isEnabled()){lastError_=QStringLiteral("Enable AI access first");return false;}
  if(!http_)http_=std::make_unique<McpHttpServer>([this](const std::string& request){return executeRemote(request);});
  if(!http_->start()){lastError_=http_->errorString();return false;}
  return true;
}
void AiBridge::stopChatGpt(){if(http_)http_->stop();}

void AiBridge::onConnection() {
  while (QLocalSocket* socket = server_->nextPendingConnection()) {
    emit clientCountChanged(++clients_);
    connect(socket, &QLocalSocket::readyRead, this, [this, socket] { onReadyRead(socket); });
    connect(socket, &QLocalSocket::disconnected, this, [this, socket] {
      emit clientCountChanged(--clients_);
      socket->deleteLater();
    });
  }
}

void AiBridge::onReadyRead(QLocalSocket* socket) {
  if (GuiProgress::busy() || asking_) {
    // A long operation is running and handing events out (or the person is being asked): requests wait
    // in the socket, in order, until it is over (P0-04).
    if (!retryPending_.contains(socket)) {
      retryPending_.insert(socket);
      QPointer<QLocalSocket> guard(socket);
      QTimer::singleShot(kBusyRetryMs, this, [this, guard] {
        if (!guard) return;
        retryPending_.remove(guard.data());
        onReadyRead(guard.data());
      });
    }
    return;
  }
  // One request per turn of the event loop: a client sending many at once
  // does not hold the window (the user's Esc, painting) until all are done.
  // A request without end (no newline in 64 MB) is refused and the client
  // let go; a client not reading its answers waits until it does.
  constexpr qint64 kMaxRequestBytes = 64 << 20;
  constexpr qint64 kMaxUnreadAnswerBytes = 64 << 20;
  auto again = [this, socket](int ms) {
    if (retryPending_.contains(socket)) return;
    retryPending_.insert(socket);
    QPointer<QLocalSocket> guard(socket);
    QTimer::singleShot(ms, this, [this, guard] {
      if (!guard) return;
      retryPending_.remove(guard.data());
      onReadyRead(guard.data());
    });
  };
  if (!socket->canReadLine()) {
    if (socket->bytesAvailable() > kMaxRequestBytes) {
      socket->write(nlohmann::json{{"ok", false}, {"error", "request too large (no end of line in 64 MB)"}}.dump().c_str());
      socket->write("\n");
      socket->flush();
      socket->disconnectFromServer();
    }
    return;
  }
  if (socket->bytesToWrite() > kMaxUnreadAnswerBytes) {
    again(50);
    return;
  }
  const QByteArray line = socket->readLine().trimmed();
  if (!line.isEmpty()) {
    // Lane blankwalk4: a request can hold a window open (ui_view_click); a client gone meanwhile took its socket with it, and the
    // answer written there ended the program when the person closed the window.
    const QPointer<QLocalSocket> guard(socket);
    const QByteArray answer = QByteArray::fromStdString(execute(line.toStdString())) + '\n';
    if (!guard || guard->state() != QLocalSocket::ConnectedState) return;
    socket->write(answer);
  }
  socket->flush();
  if (socket->canReadLine()) again(0);
}

std::string AiBridge::executeForPerson(const std::string& requestJson) {
  const QScopedValueRollback<bool> person(forPerson_, true);
  return execute(requestJson);
}

std::string AiBridge::execute(const std::string& asSent) {
  // Lane importfuzz1: what is looked at here goes down into the request as the API does, so it asks the same first.
  if (!jsonNestingWithin(asSent, kMostCommandNesting)) return api_.execute(asSent);
  std::string requestJson = asSent;
  // Only requests that change the model (or files) interrupt what the user
  // is drawing; reads, preview and view changes leave the tool's state alone
  // (review C).
  using Effect = api::CommandApi::Effect;
  const Effect effect = api_.effectOf(requestJson);
  const bool interrupts = effect == Effect::ModelWrite || effect == Effect::ExternalIo;
  if (interrupts && GuiProgress::busy()) {
    // Never inside another operation (the socket path waits instead).
    const std::string busy = nlohmann::json{
        {"ok", false},
        {"error", "The model is busy with a long operation; send the request again when it is over"}}.dump();
    if (!forPerson_) emit commandExecuted(QString(), false, QStringLiteral("busy"), effect);
    return busy;
  }
  const auto refused = [&](const QString& command, const QString& why) {
    emit commandExecuted(command, false, why, effect);
    return nlohmann::json{{"ok", false}, {"error", why.toStdString()}}.dump();
  };
  if (asking_ && !forPerson_ && (interrupts || namesUiCommand(nlohmann::json::parse(requestJson, nullptr, false))))
    return refused(QString(), QStringLiteral("AI がほかのファイルを開いてよいか、人に聞いている所です。返事の後に、もう一度送ります"));
  if (effect == Effect::ExternalIo && !forPerson_ && guard_ && api_.allowsFileCommands()) {
    auto request = nlohmann::json::parse(requestJson, nullptr, false);
    QString command, opens;
    int found = 0;
    bool readable = true;
    eachReplacing(request, [&](nlohmann::json& step) {
      ++found;
      command = QString::fromStdString(step["command"].get<std::string>());
      const auto args = step.contains("args") && step["args"].is_object() ? step["args"] : nlohmann::json::object();
      opens.clear();
      if (command == QStringLiteral("open")) {
        if (args.contains("path") && args["path"].is_string()) opens = QString::fromStdString(args["path"].get<std::string>());
        readable = readable && QFileInfo(opens).isFile();
      }
    });
    if (found > 0 && readable) {  // (a file that is not there: the command says so, and nobody need be asked)
      QString why;
      AiReplacing answer;
      {
        const QScopedValueRollback<bool> asking(asking_, true);
        answer = guard_(opens, why);
      }
      if (answer == AiReplacing::Refused) return refused(command, why);
      if (answer == AiReplacing::Allowed) {
        eachReplacing(request, [](nlohmann::json& step) {
          if (!step.contains("args") || !step["args"].is_object()) step["args"] = nlohmann::json::object();
          step["args"]["discard"] = true;
        });
        requestJson = request.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
      }
    }
  }
  if (interrupts && before_) before_();
  const std::string response = api_.execute(requestJson);
  if (interrupts && after_) after_();
  const auto request = nlohmann::json::parse(requestJson, nullptr, false);
  const auto result = nlohmann::json::parse(response, nullptr, false);
  const QString command =
      request.is_object() ? QString::fromStdString(request.value("command", std::string())) : QString();
  const bool ok = result.is_object() && result.value("ok", false);
  const QString error = ok || !result.is_object() ? QString()
                                                  : QString::fromStdString(result.value("error", std::string()));
  if (!forPerson_) emit commandExecuted(command, ok, error, effect);
  return response;
}

}  // namespace sbr::app
