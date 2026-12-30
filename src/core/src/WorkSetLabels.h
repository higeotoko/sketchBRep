#pragma once
// Lane worklist1 (docs/lanes/worklist1.md): a drawing's labels read for 「着工前に確かめる事」. A label of a detail drawing names a thing
// in its first line and what is open of it in the next (「上がり框 幅 90×せい 180」, 「材 未入力」, 「仕上げ 未入力」): read line by line it
// said 「材 未入力」 and nobody knew of what; a line broken to its column left its end alone (「み長さ 未入力）」).
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc::worklist {
// The words of one label, a line of the drawing's broken into several as one again; `dimension`: a dimension's value.
struct Label {
  std::vector<std::string> lines;
  bool dimension = false;
  std::vector<std::string> drawn = {};  // its lines as they are on the drawing, not joined
};
// Every label of the sheet but the title block's, in the sheet's order.
std::vector<Label> labelsOf(const draw::Sheet& sheet);

// What is open of one thing: 「踏板」 {厚さ, 材}; `itself`: which thing it is to be is open too (「手すりの受け 未入力」).
struct Open {
  std::string thing;
  std::vector<std::string> asks;
  bool itself = false;
};
// The things of a label with something open; empty when it is a sentence (「継手の形は 未入力」) or has nothing open.
std::vector<Open> openOf(const Label& label);
// What the words before 「未入力」 are when they are said of anything (「厚」: 「厚さ」, 「材」, 「留め方」 …); "" for a thing's own name.
std::string bareAsk(const std::string& words);
// 「踏板の厚さ・材」, 「手すりの受けと、その間隔」.
std::string openWords(const Open& open);
void addOpen(std::vector<Open>& to, const Open& open);  // the same thing's together
std::vector<Open> atoms(const Open& open);  // each of what it asks by itself
bool alike(const Open& a, const Open& b);  // the same thing, in the same or a longer name (「上りきりの框」, 「上りきりの框（段鼻）」)
bool saidBy(const Open& atom, const Open& known);  // whether `known` asks it already
bool inList(const Open& atom, const std::string& item);  // 「定着の長さ」 of a drawing's 「未入力：…」 for a bar's 「定着」 beside it

// A row of 「部分詳細図の仕様」 (部位, 内容) with something open, in atoms; the part's names are one or more (「踏板の差し込み・留め方」).
std::vector<Open> openOfRow(const std::string& part, const std::string& content);
}  // namespace sbr::doc::worklist
