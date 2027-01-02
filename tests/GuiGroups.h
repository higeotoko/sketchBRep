// One GUI test program run as several ctest entries side by side (docs/lanes/guisplit1.md).
//   program --group K/N [Qt Test's own arguments]
// runs only the test functions of group K (1..N). A function's group comes from its name alone, so
//   - a new test needs nothing here or in CMakeLists.txt: it is in exactly one group by itself,
//   - adding or removing a test does not move the others.
//   program --group alone
// runs the functions named in SBR_GROUPED_TEST_MAIN after the object: they measure time against a limit, so nothing may
// run beside them (RUN_SERIAL in CMakeLists.txt). They are in no other group.
// Without --group the program runs everything, as before.
#pragma once

#include <QByteArray>
#include <QList>
#include <QMetaMethod>
#include <QObject>
#include <QtTest/QtTest>

#include <cstdio>
#include <vector>

namespace sbr::test {

// Qt Test's rule: private slots without arguments, but not the _data functions and the four fixed names.
inline QList<QByteArray> testFunctions(const QObject& test) {
  QList<QByteArray> names;
  const QMetaObject* meta = test.metaObject();
  for (int i = meta->methodOffset(); i < meta->methodCount(); ++i) {
    const QMetaMethod method = meta->method(i);
    if (method.methodType() != QMetaMethod::Slot || method.access() != QMetaMethod::Private || method.parameterCount() != 0 ||
        method.returnMetaType().id() != QMetaType::Void)
      continue;
    const QByteArray name = method.name();
    if (name.endsWith("_data") || name == "initTestCase" || name == "cleanupTestCase" || name == "init" || name == "cleanup")
      continue;
    names.push_back(name);
  }
  return names;
}

// FNV-1a: the same on every compiler and platform (qHash is seeded).
inline int groupOf(const QByteArray& name, int groups) {
  quint32 hash = 2166136261u;
  for (const char c : name) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
  hash ^= hash >> 16;  // the low bits alone spread short names poorly
  return static_cast<int>(hash % static_cast<quint32>(groups)) + 1;
}

inline int execGroup(QObject& test, const QList<QByteArray>& alone, int argc, char** argv) {
  if (argc < 2 || qstrcmp(argv[1], "--group") != 0) return QTest::qExec(&test, argc, argv);
  const QList<QByteArray> all = testFunctions(test);
  for (const QByteArray& name : alone)
    if (!all.contains(name)) {
      std::fprintf(stderr, "to run alone, but no such test: %s\n", name.constData());
      return 2;
    }
  const bool runAlone = argc > 2 && qstrcmp(argv[2], "alone") == 0;
  const QList<QByteArray> parts = argc > 2 ? QByteArray(argv[2]).split('/') : QList<QByteArray>();
  const int group = parts.size() == 2 ? parts[0].toInt() : 0;
  const int groups = parts.size() == 2 ? parts[1].toInt() : 0;
  if (!runAlone && (group < 1 || group > groups)) {
    std::fprintf(stderr, "--group K/N (K from 1 to N) or --group alone\n");
    return 2;
  }
  QList<QByteArray> names;
  for (const QByteArray& name : all)
    if (runAlone ? alone.contains(name) : !alone.contains(name) && groupOf(name, groups) == group) names.push_back(name);
  // No function named would make Qt Test run all of them.
  if (names.isEmpty()) {
    std::fprintf(stderr, "group %s has no test function\n", argv[2]);
    return 2;
  }
  std::vector<char*> args{argv[0]};
  for (int i = 3; i < argc; ++i) args.push_back(argv[i]);
  for (QByteArray& name : names) args.push_back(name.data());
  args.push_back(nullptr);
  return QTest::qExec(&test, static_cast<int>(args.size()) - 1, args.data());
}

}  // namespace sbr::test

// In place of QTEST_MAIN(TestObject), with the same QApplication; then the names of the functions to run alone.
#define SBR_GROUPED_TEST_MAIN(TestObject, ...)                    \
  int main(int argc, char* argv[]) {                              \
    QTEST_MAIN_SETUP()                                            \
    TestObject test;                                              \
    return sbr::test::execGroup(test, {__VA_ARGS__}, argc, argv); \
  }
