// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): the hidden lines of a view as a job of its own, and the job worked out
// in a process of its own (sbr_cli --hlr-job).
//
// OCCT's hidden line removal cannot be run on two threads at once (HLRBRep_Algo::Update: lines a last digit apart, see
// Drawing.cpp), and Update is most of its time. Two processes share nothing: so the heavy jobs of a drawing set are worked
// out in worker processes at once, each exactly as one thread alone works it out. A job goes there as a file (the copies of
// the bodies in OCCT's exact binary form, and the viewer) and comes back as a file (the lines' points, every bit).
#pragma once

#include <future>
#include <memory>
#include <optional>
#include <string>

#include <TopoDS_Compound.hxx>
#include <gp_Ax2.hxx>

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

// A job as a file and back (false: not written / not read).
bool writeHiddenJob(const HiddenJob& job, const std::string& path);
bool readHiddenJob(const std::string& path, HiddenJob& job);
bool writeHiddenLines(const memo::HiddenLines& lines, const std::string& path);
std::optional<memo::HiddenLines> readHiddenLines(const std::string& path);

// The program that works a job out in a process of its own: set (setHiddenLineWorker), else the environment's
// SBR_HLR_WORKER, else sbr_cli beside the running program; empty: none (the jobs are worked out in this process).
std::string hiddenLineWorker();
// This process's number (the job files' folder is named by it).
unsigned long processId();

// Up to `count` workers (`worker --hlr-worker`, no window), each kept running for the jobs given to the pool while it is
// alive: one job at a time each, in the order given. A worker reads `in<TAB>out` lines and answers each with a line
// "SBRHLR <code>"; it ends when its input is closed (the pool ends, or this process does: on Windows the workers are
// in a job object that ends them with it). The job files are in a folder of the pool's own, removed with it.
class WorkerPool {
 public:
  WorkerPool(std::string worker, int count);
  ~WorkerPool();
  WorkerPool(const WorkerPool&) = delete;
  WorkerPool& operator=(const WorkerPool&) = delete;
  bool usable() const { return !folder_.empty(); }
  // The job's lines when a worker gave them (none: not given; the job is to be worked out here).
  std::shared_future<std::optional<memo::HiddenLines>> submit(const HiddenJob& job);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::string folder_;
};

}  // namespace sbr::draw::detail
