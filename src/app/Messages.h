#pragma once
// User-facing wording of failures (spec 07 §10): what could not be done,
// that the model is unchanged, and what to try next. The core reports in
// English; the GUI shows these Japanese explanations.

#include <string>

#include <QString>

namespace sbr::app {

// Replaces known core messages inside 'text' with explanations. Returns
// 'text' unchanged when nothing is known.
QString userMessage(const QString& text);

// The same without 「（モデルは変更されていません）」: a reason inside a longer sentence (lane uifuzz1).
QString reasonWords(const QString& text);

// A note of a drawing (the core's own few in English) as a person reads it.
QString sheetNote(const std::string& note);

// Lane uifuzz1: what the geometry kernel or a library said when it failed, for a sentence that already says what it means:
// "： " and the words when they are for a person, empty when they are the program's own (English; they go to the log).
QString kernelReason(const QString& text);

}  // namespace sbr::app
