#pragma once
// Lane importfuzz1 (docs/lanes/importfuzz1.md): files from outside are read in a process of their own.

#include <string>

namespace sbr {

// The program run for it (`<it> --read-file <request> <answer>`): set here ("": none), else the environment's
// SBR_READ_WORKER, else sbr_cli beside the running program.
void setReadWorker(const std::string& path);
std::string readWorker();

// The worker's side (sbr_cli --read-file): 0: the answer is written.
int runReadJob(const std::string& requestFile, const std::string& answerFile);

}  // namespace sbr
