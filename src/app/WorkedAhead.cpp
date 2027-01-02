#include "WorkedAhead.h"

#include <atomic>
#include <chrono>
#include <future>
#include <set>

#include <QEventLoop>
#include <QGuiApplication>
#include <QObject>
#include <QProgressDialog>
#include <QTimer>

#include "LeftJobs.h"
#include "WorkAside.h"  // kQuietWaitMs
#include "sbr/doc/Document.h"

namespace sbr::app {

namespace {
struct Copy {
  std::shared_ptr<const doc::Document> document;
  std::set<std::string> worked;
  bool atWork = false;
};
std::uint64_t times = 0;
std::size_t from = 301;
}  // namespace

std::uint64_t workedAheadTimes() { return times; }
void setWorkedAheadFrom(std::size_t things) { from = things; }

BusyCursor::BusyCursor(const doc::Document& document) : on_(document.objects().size() >= from) {
  if (on_) QGuiApplication::setOverrideCursor(Qt::WaitCursor);
}
BusyCursor::~BusyCursor() {
  if (on_) QGuiApplication::restoreOverrideCursor();
}

std::shared_ptr<const doc::Document> workedAhead(QWidget* parent, const doc::Document& document, const std::string& name,
                                                 const QString& words, const std::function<void(const doc::Document&)>& work) {
  if (document.objects().size() < from) return {std::shared_ptr<const doc::Document>(), &document};
  while (true) {
    const doc::KeptState state = document.keptState(true);
    const auto copy = document.kept<std::shared_ptr<Copy>>("worked_ahead", [] { return std::make_shared<Copy>(); }, true);
    // Another window's work still reads this copy (a window opened out of a wait): one of its own.
    const auto own = copy->atWork ? std::make_shared<Copy>() : copy;
    if (!own->document) own->document = std::make_shared<const doc::Document>(document);
    if (own->worked.count(name)) return own->document;
    ++times;
    own->atWork = true;
    auto stop = std::make_shared<std::atomic<bool>>(false);
    std::future<void> job = std::async(std::launch::async, [read = own->document, stop, work] {
      const doc::KeptStopScope scope(stop.get());
      try {
        work(*read);
      } catch (const doc::KeptStopped&) {
      }
    });
    bool ready = job.wait_for(std::chrono::milliseconds(kQuietWaitMs)) == std::future_status::ready;
    if (!ready) {
      QProgressDialog wait(words, QObject::tr("中止"), 0, 0, parent);
      wait.setObjectName(QStringLiteral("workedAheadWait"));
      wait.setWindowTitle(QObject::tr("計算しています"));
      wait.setWindowModality(Qt::ApplicationModal);
      wait.setMinimumDuration(0);
      wait.setAutoClose(false);
      wait.setAutoReset(false);
      QEventLoop loop;
      QTimer poll;
      poll.setInterval(15);
      QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        ready = job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        if (ready || wait.wasCanceled()) loop.quit();
      });
      QObject::connect(&wait, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
      poll.start();
      wait.show();
      loop.exec();
    }
    if (!ready) {  // stopped: the other thread ends by itself with its copy, which nothing else reads any more
      *stop = true;
      own->document.reset();
      own->worked.clear();
      own->atWork = false;
      leaveJob(std::move(job));
      return nullptr;
    }
    own->atWork = false;
    job.get();
    own->worked.insert(name);
    if (document.keptState(true) == state) return own->document;
    // Changed while it was worked out (another program at the model's API): what the window shows is worked out again.
  }
}

}  // namespace sbr::app
