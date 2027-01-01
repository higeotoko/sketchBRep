#pragma once
// Lane guispeed1 (docs/lanes/guispeed1.md): what a window shows, worked out before it opens, on another thread, with a word on
// the screen and a way out. A list of a whole house stopped the program for 8 s with nothing said.
//
// The other thread reads a copy of the document that is its own; the window then reads the same copy, on the screen's thread,
// once the other has ended (never both at a time). What was worked out stays with the copy (Document::kept), and the copy with
// the document (Document::kept too): opened again, the window has it at once. It is old, and made again, as soon as anything
// Document::kept counts changes: an object, a definition, a setting, a mark of the permit's list, the day. The hand work on the
// drawings' papers alone is not counted: `work` must not read it.
#include <functional>
#include <memory>
#include <string>

#include <QString>

class QWidget;

namespace sbr::doc {
class Document;
}

namespace sbr::app {

// `work` asks for what the window will ask for; it must keep it with the document it is given (Document::kept). `name` says
// which work it is. `words`: what is said while it lasts more than 0.12 s. The document to read, never changed by the caller:
// a copy, or for a small model (300 things: no wait worth a word) the document itself, `work` not called. Null: stopped by the person.
std::shared_ptr<const doc::Document> workedAhead(QWidget* parent, const doc::Document& document, const std::string& name,
                                                 const QString& words, const std::function<void(const doc::Document&)>& work);

// The waiting cursor while a change of a large model (as above) is worked out: half a second and more on a whole house when a
// wall takes its roof and its windows with it.
class BusyCursor {
 public:
  explicit BusyCursor(const doc::Document& document);
  ~BusyCursor();
  BusyCursor(const BusyCursor&) = delete;
  BusyCursor& operator=(const BusyCursor&) = delete;

 private:
  bool on_;
};

// How many times the work was started (for the tests), and the number of things from which it is done ahead.
std::uint64_t workedAheadTimes();
void setWorkedAheadFrom(std::size_t things);

}  // namespace sbr::app
