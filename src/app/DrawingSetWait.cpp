#include "DrawingSetWait.h"

#include <atomic>
#include <chrono>
#include <future>
#include <memory>

#include <QEventLoop>
#include <QObject>
#include <QProgressDialog>
#include <QTimer>

#include "LeftJobs.h"
#include "sbr/doc/Document.h"

namespace sbr::app {

namespace {
struct Left {};
struct Made {
  std::atomic<bool> left{false};
  std::atomic<int> sheets{0};
};
}  // namespace

std::optional<Result<doc::DrawingSet>> drawingSetWithWait(QWidget* parent, const doc::Document& document, const doc::DrawingSetSpec& spec) {
  auto snapshot = std::make_shared<const doc::Document>(document);
  auto evidence = spec.heightEvidence ? std::make_shared<const doc::HeightLimitEvidence>(*spec.heightEvidence) : nullptr;
  auto made = std::make_shared<Made>();
  std::future<Result<doc::DrawingSet>> job = std::async(std::launch::async, [snapshot, evidence, made, spec] {
    const doc::KeptStopScope scope(&made->left);  // lane memgrow1: as in SheetLayoutDialog
    doc::DrawingSetSpec making = spec;
    making.heightEvidence = evidence.get();
    making.onSheet = [made](const std::string&, const std::string&, const draw::Sheet&) {
      if (made->left) throw Left{};
      ++made->sheets;
    };
    try {
      return doc::drawingSet(*snapshot, making);
    } catch (const Left&) {
      return Result<doc::DrawingSet>::failure("cancelled");
    } catch (const doc::KeptStopped&) {
      return Result<doc::DrawingSet>::failure("cancelled");
    }
  });
  if (job.wait_for(std::chrono::milliseconds(400)) == std::future_status::ready) return job.get();

  QProgressDialog wait(QObject::tr("図面一式を作っています…"), QObject::tr("中止"), 0, 0, parent);
  wait.setObjectName(QStringLiteral("drawingSetWait"));
  wait.setWindowTitle(QObject::tr("図面一式"));
  wait.setWindowModality(Qt::ApplicationModal);
  wait.setMinimumDuration(0);
  wait.setAutoClose(false);
  wait.setAutoReset(false);
  QEventLoop loop;
  QTimer poll;
  poll.setInterval(30);
  bool ready = false;
  QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
    if (wait.wasCanceled()) return loop.quit();
    if (const int n = made->sheets; n > 0) wait.setLabelText(QObject::tr("図面一式を作っています…　%1 枚できました").arg(n));
    if (job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    ready = true;
    loop.quit();
  });
  QObject::connect(&wait, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
  poll.start();
  wait.show();
  loop.exec();
  if (ready) return job.get();
  made->left = true;
  leaveJob(std::move(job));
  return std::nullopt;
}

}  // namespace sbr::app
