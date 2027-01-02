#pragma once
// Bridge for external AI agents (local sbr_mcp and optional ChatGPT HTTP).
//
// Off by default. When enabled, a QLocalServer (named pipe on Windows,
// user-only access) accepts one CommandApi request per line and executes it
// on the GUI thread through the same doc::Modeler as the tools, so every AI
// edit is validated, shown immediately and undoable with Ctrl+Z.

#include <functional>
#include <memory>
#include <vector>

#include <QObject>
#include <QSet>
#include <QString>

#include "sbr/api/CommandApi.h"

class QLocalServer;
class QLocalSocket;

namespace sbr::app {

class McpHttpServer;
// What the person said to an agent opening another file over changes not saved.
enum class AiReplacing : int { AsSent, Allowed, Refused };

class AiBridge : public QObject {
  Q_OBJECT
 public:
  AiBridge(doc::Modeler& modeler, std::vector<api::CommandApi::Extension> extensions,
           QObject* parent = nullptr);
  ~AiBridge() override;

  // Called around each request that writes the model or files (e.g. to
  // cancel an unfinished drawing tool); reads and view changes skip them.
  void setHooks(std::function<void()> before, std::function<void()> after);

  // Lane worksafe1 (docs/406 その10): an agent's request that puts another document in this one's place (open, new_document;
  // also in a batch) goes to the person first. `opens`: the file (empty: a new model). Refused: `why` says it.
  using ReplaceGuard = std::function<AiReplacing(const QString& opens, QString& why)>;
  void setReplaceGuard(ReplaceGuard guard) { guard_ = std::move(guard); }
  bool askingPerson() const { return asking_; }

  bool setEnabled(bool enabled);  // false if the server could not listen
  // Whether an agent may save a copy of the model as a new file (docs/111).
  void setAllowSaveCopy(bool allow) { api_.setAllowSaveCopy(allow); }
  bool allowsSaveCopy() const { return api_.allowsSaveCopy(); }
  // docs/242: everything for the agent on this PC (the owner's principle: MCP as thick as it can
  // be): the file commands (save, open, export to any path) and the app's windows (ui_*). On by
  // default; the owner can turn it off. Not for the ChatGPT connection (executeRemote).
  void setDebugMode(bool on);
  bool debugMode() const { return debug_; }
  // A request from the ChatGPT connection (from the cloud through the owner's tunnel): as
  // execute, but no file commands and no ui_* commands (also not inside a batch).
  std::string executeRemote(const std::string& requestJson);
  bool isEnabled() const;
  QString serverName() const;
  QString lastError() const { return lastError_; }
  bool startChatGpt();
  void stopChatGpt();
  McpHttpServer* chatGptServer() const { return http_.get(); }

  // Same entry point as a socket request (used by tests).
  std::string execute(const std::string& requestJson);
  // Lane guidefix1 (docs/lanes/guide2.md 不具合 22): the same for a window's own button (耐力壁を入れる, 間取り ...): a person
  // did it, so it is not announced as the AI's (「AI が操作しました」); the window says itself what came of it.
  std::string executeForPerson(const std::string& requestJson);

 signals:
  void commandExecuted(const QString& command, bool ok, const QString& error, api::CommandApi::Effect effect);
  void clientCountChanged(int count);

 private:
  bool forPerson_ = false;  // lane guidefix1
  void onConnection();
  void onReadyRead(QLocalSocket* socket);

  api::CommandApi api_;
  std::unique_ptr<McpHttpServer> http_;
  std::unique_ptr<QLocalServer> server_;
  std::function<void()> before_, after_;
  ReplaceGuard guard_;
  bool asking_ = false;  // the person is being asked: nothing else of an agent's goes on until the answer
  static constexpr int kBusyRetryMs = 100;
  QSet<QLocalSocket*> retryPending_;  // sockets waiting for a long operation
  int clients_ = 0;
  QString lastError_;
  bool debug_ = false;
};

}  // namespace sbr::app
