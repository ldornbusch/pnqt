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

void applyEditorColors(ScintillaEditBase *sci, const Theme &theme)
{
    StyleApplier::applyEditorColors(sci, theme);
    CharInfo::Marks::setupView(sci);
}

}   // namespace EditorStyle
