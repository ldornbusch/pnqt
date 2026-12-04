#pragma once

#include "editor/EditorView.h"

#include <QPointer>

// Minimap (PN-Qt addition, View > Minimap): a narrow overview of the whole
// document on the right edge of an editor view. A second Scintilla view on
// the same document at minimum zoom, so highlighting, theme, night mode and
// Mark All hits come for free and the text is not copied.
//
// It never takes input: clicks and drags scroll the editor (the visible part
// is shaded), the wheel scrolls the editor. It lives in a right viewport
// margin of its editor view, so splits and the window overlay keep working.
class Minimap : public ScintillaEditBase {
    Q_OBJECT
public:
    explicit Minimap(EditorView *editor);
    ~Minimap() override;

    EditorView *editor() const { return m_editor; }
    static int defaultWidth();

    // Copies the editor's styles and indicators (after a scheme/theme change).
    void restyle();
    // Follows the editor's scroll position.
    void sync();

    // First document line shown, and the shaded range (document lines).
    int firstLine() const;
    QPair<int, int> shadedLines() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void place();
    int lineAt(int y) const;
    void scrollEditorTo(int topLine);

    QPointer<EditorView> m_editor;
    QRect m_shadeRect;      // the lines the editor shows (viewport coordinates)
    QColor m_shadeColour;
    QColor m_stripColour = Qt::white;
    int m_dragOffset = -1;   // lines between the click and the shaded top, while dragging
    bool m_syncing = false;
};
