#include "FollowGhost.h"

#include <atomic>
#include <chrono>
#include <exception>

#include <Standard_Failure.hxx>

#include "sbr/geom/Progress.h"

namespace sbr::app {
namespace {

// A shadow quicker than this is made while the mouse waits (about two pictures of the screen).
double quickMs = 40.0;
int besideSoFar = 0;
// A model with more walls than this is not tried on the window's thread first.
constexpr int kFewWalls = 16;
// The mouse stays this long (ms) before a shadow is begun on the other thread.
constexpr double kPause = 60.0;

// Stops the kernel on the other thread.
class Stopped : public geom::CancellableProgress {
 public:
  explicit Stopped(std::shared_ptr<const std::atomic<bool>> up) : up_(std::move(up)) {}

 protected:
  Standard_Boolean UserBreak() override { return up_->load() ? Standard_True : Standard_False; }
  void Show(const Message_ProgressScope&, const Standard_Boolean) override {}

 private:
  std::shared_ptr<const std::atomic<bool>> up_;
};

double msSince(std::chrono::steady_clock::time_point start) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

struct FollowGhost::Job {
  Place place;
  std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
  struct Made {
    TopoDS_Shape shape;
    double ms = 0.0;
  };
  std::future<Made> made;
};

void FollowGhost::setQuickMs(double ms) { quickMs = ms; }
int FollowGhost::madeBeside() { return besideSoFar; }

FollowGhost::FollowGhost(std::function<void()> ready) : ready_(std::move(ready)) {
  poll_.setInterval(15);
  QObject::connect(&poll_, &QTimer::timeout, &poll_, [this] { poll(); });
}

FollowGhost::~FollowGhost() { stop(); }

bool FollowGhost::same(const Place& a, const Place& b) {
  if (a.sequence != b.sequence || a.ids != b.ids) return false;
  for (int row = 1; row <= 3; ++row)
    for (int column = 1; column <= 4; ++column)
      if (a.delta.Value(row, column) != b.delta.Value(row, column)) return false;
  return true;
}

std::optional<TopoDS_Shape> FollowGhost::at(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& ids, const gp_Trsf& delta) {
  modeler_ = &modeler;
  const Place place{modeler.document().sequence(), ids, delta};
  if (made_ && same(*made_, place)) {
    wanted_.reset();
    return shape_;
  }
  if (!modeler.movesWall(ids)) return TopoDS_Shape();
  if (costOf_ != ids) {
    costOf_ = ids;
    int walls = 0;
    for (const doc::Object& o : modeler.document().objects()) {
      const auto kind = o.attributes.find("kind");
      walls += kind != o.attributes.end() && kind->second == "wall" ? 1 : 0;
    }
    cost_ = walls > kFewWalls ? quickMs + 1.0 : 0.0;
  }
  if (cost_ <= quickMs && !job_) {
    const auto start = std::chrono::steady_clock::now();
    shape_ = modeler.followPreview(ids, delta);
    made_ = place;
    wanted_.reset();
    cost_ = msSince(start);
    return shape_;
  }
  if (!wanted_ || !same(*wanted_, place)) {
    wanted_ = place;
    wantedAt_ = std::chrono::steady_clock::now();
  }
  if (job_ && !same(job_->place, place)) job_->stop->store(true);  // the mouse went on: that one is not wanted any more
  poll_.start();
  return std::nullopt;
}

void FollowGhost::start(const doc::Modeler& modeler) {
  job_ = std::make_shared<Job>();
  job_->place = *wanted_;
  auto snapshot = std::make_shared<const doc::Document>(modeler.document());
  job_->made = std::async(std::launch::async, [snapshot, place = job_->place, stop = job_->stop] {
    Job::Made out;
    const auto start = std::chrono::steady_clock::now();
    geom::setProgressIndicator(new Stopped(stop));
    try {
      out.shape = doc::Modeler::followPreviewOf(*snapshot, place.ids, place.delta);
    } catch (const Standard_Failure&) {  // no shadow; the move itself says what is wrong
    } catch (const std::exception&) {
    }
    geom::setProgressIndicator(nullptr);
    out.ms = msSince(start);
    return out;
  });
}

void FollowGhost::finish(bool wait) {
  if (!job_ || (!wait && job_->made.wait_for(std::chrono::seconds(0)) != std::future_status::ready)) return;
  const auto job = std::move(job_);
  job_.reset();
  Job::Made made = job->made.get();
  if (job->stop->load()) return;  // stopped somewhere on the way: not to be shown
  ++besideSoFar;
  shape_ = made.shape;
  made_ = job->place;
  cost_ = made.ms;
}

void FollowGhost::poll() {
  finish(false);
  if (job_) return;
  if (wanted_ && (!modeler_ || modeler_->document().sequence() != wanted_->sequence)) wanted_.reset();  // changed under it: the next step of the mouse asks again
  if (!wanted_) {
    poll_.stop();
  } else if (made_ && same(*made_, *wanted_)) {
    poll_.stop();
    wanted_.reset();
    ready_();
  } else if (msSince(wantedAt_) >= kPause) {
    start(*modeler_);
  }
}

void FollowGhost::settle(const gp_Trsf& delta) {
  poll_.stop();
  wanted_.reset();
  if (!job_) return;
  Place now = job_->place;
  now.delta = delta;
  if (!same(now, job_->place)) job_->stop->store(true);
  finish(true);
}

void FollowGhost::stop() {
  poll_.stop();
  wanted_.reset();
  if (job_) {
    job_->stop->store(true);
    finish(true);
  }
  made_.reset();
  shape_.Nullify();
  costOf_.clear();
}

}  // namespace sbr::app
