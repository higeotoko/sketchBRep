#pragma once
// Lane importfuzz1 (docs/lanes/importfuzz1.md): files from outside are read in a process of their own.

#include <string>

namespace sbr {

// The program run for it (`<it> --read-file <request> <answer>`): set here ("": none), else the environment's
// SBR_READ_WORKER, else sbr_cli beside the running program.
void setReadWorker(const std::string& path);
std::string readWorker();

// Lane base522: the last file was read in this program all the same: the worker is not there (not when it was turned off), could not
// be started, or does not answer even to a greeting (an antivirus that stops it, a DLL missing). In words; empty: no trouble.
enum class ReadWorkerTrouble { None, Missing, NotStarted, Stopped };
ReadWorkerTrouble readWorkerTrouble();
std::string readWorkerTroubleWords();

// The worker's side (sbr_cli --read-file): 0: the answer is written.
int runReadJob(const std::string& requestFile, const std::string& answerFile);

}  // namespace sbr
