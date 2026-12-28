#pragma once
// Included before every C++ file of the Xbox build. The C library of these apps has no environment: the game's
// variables (its test hooks, mostly) come from the file its start reads (start.cpp), kept here.
#include <cstdlib>
#include <string>

const char* xboxGetenv(const char* name);
void xboxSetenv(const std::string& name, const std::string& value);
// (pipelines.cpp) The compiled programs kept from one launch to the next, in this folder; what became of them since the last telling.
void xboxPipelines(const std::string& folder);
void xboxPipelinesTell(const char* when);
inline const char* xboxStdGetenv(const char* n) { return xboxGetenv(n); }
namespace std { using ::xboxStdGetenv; }
#define getenv xboxStdGetenv
