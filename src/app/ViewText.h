#pragma once
// Lane base522: the one entrance of the letters drawn in the 3D view and the plans. The kernel's own font has no full-width punctuation
// (「：（）」 came out blank), and looks for a Japanese one for the kanji and kana alone: here the whole text is in one Japanese font,
// and a letter that font lacks is written with others. Every label of the view is made here (tests/test_viewtext_gui.cpp sees to it).
#include <string>

#include <AIS_TextLabel.hxx>

namespace sbr::app {

// UTF-8, as it is written in the view.
std::string viewWords(const std::string& words);
Handle(AIS_TextLabel) viewLabel(const std::string& words);
void setViewLabel(const Handle(AIS_TextLabel)& label, const std::string& words);

// The font in use; empty where the computer has no Japanese one (the kernel's own is used then, and the text is left as it is).
std::string viewFont();
bool viewFontHas(char32_t letter);

}  // namespace sbr::app
