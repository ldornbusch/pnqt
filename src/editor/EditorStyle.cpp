#include "editor/EditorStyle.h"

#include "editor/CharInfo.h"
#include "editor/Fade.h"
#include "features/HighlightPatterns.h"
#include "schemes/StyleApplier.h"

namespace EditorStyle {

void apply(ScintillaEditBase *sci, const Scheme &scheme, const Theme &theme)
{
    StyleApplier::apply(sci, scheme, theme);
    Fade::setupView(sci);
    HighlightPatterns::setupView(sci);
    CharInfo::Marks::setupView(sci);
}

void applyEditorColours(ScintillaEditBase *sci, const Theme &theme)
{
    StyleApplier::applyEditorColours(sci, theme);
    CharInfo::Marks::setupView(sci);
}

}   // namespace EditorStyle
