#pragma once

#include <ScintillaEditBase.h>

class Minimap;

// The Scintilla view used in editor windows. Adds two viewport margins:
// an empty band above the text (the window overlay uses it for spacer rows
// before line 1; Scintilla can only show spacer rows below a line, as
// annotations) and a strip on the right for the minimap.
class EditorView : public ScintillaEditBase {
public:
    using ScintillaEditBase::ScintillaEditBase;
    ~EditorView() override;   // deletes the minimap while this view is complete

    int topPadding() const { return m_topPadding; }
    void setTopPadding(int pixels)
    {
        if (pixels == m_topPadding)
            return;
        m_topPadding = pixels;
        updateMargins();
    }

    int rightMargin() const { return m_rightMargin; }
    void setRightMargin(int pixels)
    {
        if (pixels == m_rightMargin)
            return;
        m_rightMargin = pixels;
        updateMargins();
    }

    Minimap *minimap() const { return m_minimap; }
    void setMinimap(Minimap *m) { m_minimap = m; }   // called by Minimap

private:
    void updateMargins() { setViewportMargins(0, m_topPadding, m_rightMargin, 0); }

    int m_topPadding = 0;
    int m_rightMargin = 0;
    Minimap *m_minimap = nullptr;
};
