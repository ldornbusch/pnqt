#pragma once

#include <ScintillaEditBase.h>

// The Scintilla view used in editor windows. Adds an empty band above the
// text: the window overlay uses it for spacer rows before line 1 (Scintilla
// can only show spacer rows below a line, as annotations).
class EditorView : public ScintillaEditBase {
public:
    using ScintillaEditBase::ScintillaEditBase;

    int topPadding() const { return m_topPadding; }
    void setTopPadding(int pixels)
    {
        if (pixels == m_topPadding)
            return;
        m_topPadding = pixels;
        setViewportMargins(0, pixels, 0, 0);
    }

private:
    int m_topPadding = 0;
};
