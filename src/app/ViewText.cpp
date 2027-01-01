#include "ViewText.h"

#include <cstdlib>
#include <map>

#include <Font_FTFont.hxx>
#include <Font_FontMgr.hxx>
#include <QString>
#include <TCollection_ExtendedString.hxx>

namespace sbr::app {
namespace {

struct Face {
  std::string name;
  Handle(Font_FTFont) font;
};

const Face& face() {
  static const Face found = [] {
    const char* asked = std::getenv("SBR_VIEW_FONT");  // (the tests: another computer's font)
    for (const char* name : {asked ? asked : "Meiryo", "Meiryo", "MS Gothic", "Yu Gothic", "BIZ UDGothic", "Noto Sans CJK JP", "IPAexGothic", "IPAGothic", "TakaoGothic", "VL Gothic", "Hiragino Sans"}) {
      const Handle(Font_SystemFont) known = Font_FontMgr::GetInstance()->GetFont(name);
      if (known.IsNull()) continue;
      Font_FTFontParams size;
      size.PointSize = 15;
      const Handle(Font_FTFont) font = Font_FTFont::FindAndCreate(name, Font_FontAspect_Regular, size, Font_StrictLevel_Strict);
      if (!font.IsNull() && font->HasSymbol(U'壁') && font->HasSymbol(U'（')) return Face{name, font};
    }
    return Face{};
  }();
  return found;
}

// Written with letters every font has; what is not here goes by what the letter is made of (㎡ → m2, ① → 1).
const std::map<char32_t, const char*>& others() {
  static const std::map<char32_t, const char*> words = {
      {U'、', ", "}, {U'。', ". "}, {U'・', "/"}, {U'「', "\""}, {U'」', "\""}, {U'『', "\""}, {U'』', "\""}, {U'【', "["}, {U'】', "]"}, {U'〔', "("}, {U'〕', ")"},
      {U'〜', "~"}, {U'–', "-"}, {U'—', "-"}, {U'−', "-"}, {U'─', "-"}, {U'━', "-"}, {U'×', "x"}, {U'÷', "/"}, {U'±', "+-"}, {U'≧', ">="}, {U'≦', "<="},
      {U'≒', "="}, {U'→', "->"}, {U'←', "<-"}, {U'↑', "^"}, {U'↓', "v"}, {U'⇔', "<->"}, {U'↔', "<->"}, {U'›', ">"}, {U'‹', "<"}, {U'°', "度"}, {U'φ', "径"}, {U'Φ', "径"}, {U'⌀', "径"},
      {U'▼', "v"}, {U'▽', "v"}, {U'▲', "^"}, {U'△', "^"}, {U'●', "*"}, {U'○', "o"}, {U'◎', "o"}, {U'■', "*"}, {U'□', "[]"}, {U'☆', "*"}, {U'★', "*"}, {U'✓', "レ"}, {U'✔', "レ"},
      {U'\u2011', "-"}, {U'\u2009', " "}, {U'\u00a0', " "}, {U'\u200b', ""}, {U'⚠', "!"}, {U'≤', "<="}, {U'≥', ">="}, {U'▸', ">"}, {U'▾', "v"}, {U'☑', "レ"}, {U'✎', "*"}, {U'✕', "x"}, {U'\ufe0f', ""}};
  return words;
}

}  // namespace

std::string viewFont() { return face().name; }

bool viewFontHas(char32_t letter) { return !face().font.IsNull() && face().font->HasSymbol(letter); }

std::string viewWords(const std::string& words) {
  if (face().font.IsNull()) return words;
  QString out;
  const auto put = [&out](char32_t c) { out += QString::fromUcs4(&c, 1); };
  for (const char32_t c : QString::fromStdString(words).toStdU32String()) {
    if (c < 0x80 || viewFontHas(c)) {
      put(c);
    } else if (const auto it = others().find(c); it != others().end()) {
      out += QString::fromUtf8(it->second);
    } else {
      bool any = false;
      for (const char32_t part : QString::fromUcs4(&c, 1).normalized(QString::NormalizationForm_KD).toStdU32String())
        if (part != c && (part < 0x80 || viewFontHas(part))) put(part), any = true;
      if (!any) out += QStringLiteral("?");  // told, not a blank
    }
  }
  return out.toStdString();
}

void setViewLabel(const Handle(AIS_TextLabel)& label, const std::string& words) {
  label->SetText(TCollection_ExtendedString(viewWords(words).c_str(), Standard_True));  // UTF-8
}

Handle(AIS_TextLabel) viewLabel(const std::string& words) {
  Handle(AIS_TextLabel) label = new AIS_TextLabel();
  if (!face().name.empty()) label->SetFont(face().name.c_str());
  setViewLabel(label, words);
  return label;
}

}  // namespace sbr::app
