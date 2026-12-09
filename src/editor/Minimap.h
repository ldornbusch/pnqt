#pragma once

#include "editor/EditorView.h"

#include <QContextMenuEvent>
#include <QImage>
#include <QKeyEvent>
#include <QPointer>
#include <QWidget>

class QTimer;

// Minimap (PN-Qt addition, View > Minimap): a narrow overview of the
// document on the right edge of an editor view.
//
// A picture, not a second editor: every character is a small block in the
// color of its style, drawn into an image that is made again when the text,
// its styles or the scroll position change. Showing it is one copy of that
// image, so moving, uncovering or activating a window costs nothing. (It used
// to be a second Scintilla view at minimum zoom: each repaint laid out and
// drew several hundred lines of real text, which made switching between
// windows slow.) Mark All hits, the selected word and highlight patterns show
// as colored stretches.
//
// It never takes input: clicks and drags scroll the editor (the visible part
// is shaded), the wheel scrolls the editor. It lives in a right viewport
// margin of its editor view, so splits and the window overlay keep working.
class Minimap : public QWidget {
    Q_OBJECT
public:
    explicit Minimap(EditorView *editor);
    ~Minimap() override;

    EditorView *editor() const { return m_editor; }
    static int defaultWidth();
    static constexpr int kLineHeight = 3;   // pixels a line: 2 of ink, 1 of room

    // Takes the editor's colors again (after a scheme/theme change).
    void restyle();
    // Follows the editor's scroll position and makes the picture again if
    // something changed.
    void sync();

    // First document line shown, and the shaded range (document lines).
    int firstLine() const { return m_first; }
    QPair<int, int> shadedLines() const;

    QImage image() const { return m_image; }   // the picture, for tests
    int renders() const { return m_renders; }  // times it was made, for tests

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override { mousePressEvent(event); }
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    // Nothing reaches the editor through the minimap: an event it does not
    // take would go on to its parent, the editor view.
    void keyPressEvent(QKeyEvent *event) override { event->accept(); }
    void keyReleaseEvent(QKeyEvent *event) override { event->accept(); }
    void contextMenuEvent(QContextMenuEvent *event) override { event->accept(); }

private:
    void place();
    void changed();   // text or styles changed: a new picture soon
    // Whether [position, position + length) is on lines in the picture.
    bool shows(sptr_t position, sptr_t length) const;
    void render();
    int lineAt(int y) const;
    void scrollEditorTo(int topLine);

    QPointer<EditorView> m_editor;
    QTimer *m_timer;
    QImage m_image;
    bool m_dirty = true;
    int m_first = 0;         // first document line in the picture
    int m_renders = 0;
    QRgb m_ink[256] = {};    // per style: the text color, softened toward the background
    QRgb m_paper[256] = {};  // per style: its background
    QRgb m_back = 0;         // the default background
    QRect m_shadeRect;       // the lines the editor shows
    QColor m_shadeColor;
    int m_dragOffset = -1;   // pixels between the click and the shaded top, while dragging
};
