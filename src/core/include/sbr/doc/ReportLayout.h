#pragma once

// Lane report1 (docs/lanes/structurecalc.md): a report's pages (A4 upright): headings, paragraphs, tables and drawings one under
// another, broken into pages. The drawing sheets (draw::tableSheet) are lying A4..A1 with one table each; a calculation
// book has several short tables on a page and long ones that go on over pages with their headings repeated.
// Everything is in paper mm (Sheet::scale 1), so the same writers (PDF, DXF, JWW, pictures) take the pages.

#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

// The width a text takes at `height` (mm): full-width characters as wide as high, ASCII 0.6.
double reportTextWidth(const std::string& text, double height);
// The text in lines no wider than `width`: a word or a number is not cut unless it alone is wider; a closing mark does not
// begin a line and an opening one does not end one. Line feeds are kept.
std::vector<std::string> reportLines(const std::string& text, double width, double height);

class ReportPaper {
 public:
  struct Page {
    std::vector<draw::Item> items;
    std::string chapter;  // the running head
    int part = 0;         // the chapter's page, from 1
    std::string shows;    // the figures on it, short: 「Y7 通り」 (the list of the sheets)
  };
  static constexpr double kWidth = 210.0, kHeight = 297.0;
  static constexpr double kLeft = 24.0, kRight = 194.0;  // the binding side is wider
  static constexpr double kTop = 275.0, kBottom = 20.0;

  // A new page with the chapter's heading.
  void chapter(const std::string& title);
  void section(const std::string& title);     // kept with what follows it
  void paragraph(const std::string& text, double height = 2.9);
  void bullets(const std::vector<std::string>& texts);
  // The table by its title (none: ""), its rows whole on a page, the headings repeated on each; its notes under it.
  void table(const draw::Table& table);
  // A laid out drawing (layoutSheet without a frame) at its own scale, its middle on the page's middle, a caption under it.
  // `reduce` < 1: the drawing with its words made that much smaller (its scale drawing.scale / reduce).
  // `turned`: a quarter turn, its head to the left. False when it is larger than a page (nothing drawn).
  bool figure(const draw::Sheet& drawing, const std::string& caption, double reduce = 1.0, bool turned = false);
  void gap(double mm);
  int page() const { return static_cast<int>(pages_.size()); }  // from 1; 0: none yet
  std::vector<Page>& pages() { return pages_; }

  // The words put at a point of the page now being written (the cover's).
  void words(double x, double y, const std::string& text, double height, int align = 0);
  void rule(double x0, double y0, double x1, double y1, double width, int rgb = 0);

 private:
  void newPage();
  void need(double mm);  // a new page when less is left
  std::vector<Page> pages_;
  std::string chapter_;
  int part_ = 0;
  double y_ = 0;
  std::string section_;  // waiting for what follows it
  void flushSection(double following);
};

// The pages as sheets, each with its running head and 「頁 n／m」 (規則第1条の3 表三の備考: 通し頁).
std::vector<draw::Sheet> reportSheets(const std::vector<ReportPaper::Page>& pages, const std::string& project, const std::string& foot);

}  // namespace sbr::doc
