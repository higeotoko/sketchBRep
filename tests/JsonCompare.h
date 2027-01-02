// How a json value is written when a QCOMPARE of it fails (docs/lanes/winci1.md).
//
// Without this Qt Test asks whether a json can be written to QDebug; a json turns into any type, so the compiler tries
// every type QDebug writes, Windows' MSG among them, which is only declared here (OCCT defines NOUSER: even <windows.h>
// does not give its members). The newer MSVC (14.52, CI) refuses that: error C2139. Answered here, it is never asked.
//
// On Windows tests/QtTestJson.cmake puts this file in front of every test that links Qt6::Test: nothing to include.
#pragma once
#include <QtTest/qtestcase.h>

#if __has_include(<nlohmann/json.hpp>)
#include <nlohmann/json.hpp>

namespace QTest {
template <>
inline char* toString<nlohmann::json>(const nlohmann::json& value) {
  return qstrdup(value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
}
}  // namespace QTest
#endif
