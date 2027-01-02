// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): the hidden lines of a view as a job of its own, and the job worked out
// in a process of its own (sbr_cli --hlr-job).
//
// OCCT's hidden line removal cannot be run on two threads at once (HLRBRep_Algo::Update: lines a last digit apart, see
// Drawing.cpp), and Update is most of its time. Two processes share nothing: so the heavy jobs of a drawing set are worked
// out in worker processes at once, each exactly as one thread alone works it out. A job goes there as a file (the copies of
// the bodies in OCCT's exact binary form, and the viewer) and comes back as a file (the lines' points, every bit).
#pragma once

#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <string>
#include <vector>

#include <TopoDS_Compound.hxx>
#include <gp_Ax2.hxx>
#include <gp_Ax3.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "DrawMemo.h"

namespace sbr::draw::detail {

// The bodies go as their exact binary form (OCCT's BinTools, without meshes), made once on the thread that makes the view,
// and are read back from these same bytes wherever the job is worked out: in this process or in a worker. (Read back, a
// shape is not every bit the one written, e.g. an axis is made square again; so both sides read the same bytes, and a job
// gives the same lines wherever it is worked out. Before this lane the hidden lines were of the copies themselves: the
// lines a last digit apart at most, docs/lanes/perfdrawings3.md §3.)
struct HiddenJob {
  std::string bodies;  // the bodies before the viewer, in their order, as one compound in BinTools' form
  gp_Ax2 axes;         // the viewer
  double deflection = 0.0;
  bool hidden = false;  // the hidden lines too (dashed)
};
// The bodies as a job's bytes (only read; not the model's own shapes put in a compound: see Drawing.cpp).
std::string bodiesOf(const TopoDS_Compound& seen);

// The job worked out on this thread (Drawing.cpp). Throws Standard_Failure as OCCT does.
memo::HiddenLines hiddenLinesOf(const HiddenJob& job);

// A job as bytes and its answer back (none: not read).
std::string bytesOf(const HiddenJob& job);
std::optional<HiddenJob> hiddenJobOf(const std::string& bytes);
std::optional<memo::HiddenLines> hiddenLinesIn(const std::string& answer);

// Lane perf5 (docs/lanes/perf5.md): the other steps of a drawing set given to the workers: bodies cut by a view's plane, and
// (Schedules.cpp) the building's parts measured against the height limits. OCCT's booleans do give the same on two threads
// at once, but hardly sooner than on one: every one of them counts the uses of one allocator of the whole process.
//
// The rule all the kinds keep: a job is bytes, its answer is bytes, and there is one way from the one to the other
// (workedOut), whichever process goes it. So what comes out does not depend on how many workers there are, or on whether
// there are any; and a step done without the workers goes the same way (cutOf on the body's bytes).
std::string heightJobWorkedOut(const std::string& job);  // Schedules.cpp: a kHeightJob
std::string workedOut(const std::string& job);          // "": not worked out (the kernel failed, or no such job)

// A shape as bytes (OCCT's exact binary form, without meshes; the shape is only read), and back.
std::string shapeBytes(const TopoDS_Shape& shape);
TopoDS_Shape shapeOf(const std::string& bytes);

// How a view cuts: its plane (the frame's), the box of what is kept behind it, the curves' deflection.
struct CutPlane {
  gp_Ax3 frame;
  double deflection = 0.0;
  gp_Pnt boxOrigin;
  double big = 0.0, keepDepth = 0.0;
};
struct BodyCut {
  bool made = false;         // false: the kernel failed
  bool sectionDone = false;  // the cut's lines worked out
  std::vector<Item> lines;
  memo::KeptPart part;
};
// One body (shapeBytes) cut, on this thread (Drawing.cpp). Throws Standard_Failure as OCCT does.
BodyCut cutOf(const std::string& body, const CutPlane& plane);
std::string cutJob(const CutPlane& plane, const std::vector<std::string>& bodies);
std::vector<BodyCut> cutsIn(const std::string& answer);  // in the bodies' order; empty: not read

// Bytes put together and read back by the jobs' makers: every bit of a number, a text with its length.
class Packer {
 public:
  template <class T>
  void raw(const T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    bytes_.append(reinterpret_cast<const char*>(&v), sizeof v);
  }
  void text(const std::string& s) {
    raw(static_cast<std::uint64_t>(s.size()));
    bytes_ += s;
  }
  std::string take() { return std::move(bytes_); }

 private:
  std::string bytes_;
};
class Unpacker {
 public:
  explicit Unpacker(const std::string& bytes) : bytes_(bytes) {}
  template <class T>
  bool raw(T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    if (bytes_.size() - at_ < sizeof v) return false;
    std::memcpy(&v, bytes_.data() + at_, sizeof v);
    at_ += sizeof v;
    return true;
  }
  bool text(std::string& s) {
    std::uint64_t n = 0;
    if (!raw(n) || bytes_.size() - at_ < n) return false;
    s.assign(bytes_, at_, static_cast<std::size_t>(n));
    at_ += static_cast<std::size_t>(n);
    return true;
  }

 private:
  const std::string& bytes_;
  std::size_t at_ = 0;
};
inline constexpr std::uint32_t kHiddenJob = 0x4a524c48;  // "HLRJ"
inline constexpr std::uint32_t kCutJob = 0x4a545543;     // "CUTJ"
inline constexpr std::uint32_t kHeightJob = 0x4a544748;  // "HGTJ" (Schedules.cpp)

// The program that works a job out in a process of its own: set (setHiddenLineWorker), else the environment's
// SBR_HLR_WORKER, else sbr_cli beside the running program; empty: none (the jobs are worked out in this process).
std::string hiddenLineWorker();
// This process's number (the job files' folder is named by it).
unsigned long processId();

// Up to `count` workers (`worker --hlr-worker`, no window), each kept running for the jobs given to the pool while it is
// alive: one job at a time each, in the order given. A worker reads `in<TAB>out` lines and answers each with a line
// "SBRHLR <code>"; it ends when its input is closed (the pool ends, or this process does: on Windows the workers are
// in a job object that ends them with it). The job files are in a folder of the pool's own, removed with it.
// Lane perf5: a set's one pool (workersOf), a worker started when there is a job for it; and the thread that waits for an
// answer works the job out itself when no worker has begun it.
class WorkerPool {
 public:
  WorkerPool(std::string worker, int count);
  ~WorkerPool();
  WorkerPool(const WorkerPool&) = delete;
  WorkerPool& operator=(const WorkerPool&) = delete;
  bool usable() const { return !folder_.empty(); }
  struct Task;
  using Ticket = std::shared_ptr<Task>;
  // `first`: before the ones waiting that are not (its asker stands still until it is done).
  Ticket submit(std::string job, bool first = false);
  // The job's answer: a worker's, or worked out here when none has begun it (or it failed there). "": it fails here too.
  std::string answer(const Ticket& ticket);
  // Lane drawspeed1 (DrawTogether.h), for the steps of a set in turns: whether the answer is there; how many jobs no worker
  // has begun; how many answers there have been; and, with nothing else to do, the smallest job of the line worked out
  // here (the turn is free again soonest), or with none the wait for an answer past the `seen` ones.
  bool answered(const Ticket& ticket);
  std::size_t inLine();
  std::size_t answers();
  void help(std::size_t seen);
  // After an answer "": the job's bytes back (to work it out where its failure is told).
  std::string jobOf(const Ticket& ticket);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::string folder_;
};
// The workers of the store's use (none: drawingThreads() 1, or no worker program): started when first asked for, ended with
// the use.
WorkerPool* workersOf(memo::Store& store);
// The jobs' answers, in their order, by the workers and this thread together (no workers: by this thread).
std::vector<std::string> workedOutAll(WorkerPool* workers, std::vector<std::string> jobs);

}  // namespace sbr::draw::detail
