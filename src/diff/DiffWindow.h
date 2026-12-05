#pragma once

#include "diff/DiffLayout.h"
#include "editor/TextFile.h"
#include "features/LineDiff.h"

#include <QMdiSubWindow>
#include <QPointer>
#include <QColor>
#include <QTimer>

class EditorChild;
class EditorView;
class OverviewBar;
class QLabel;
class QSlider;
class QSplitter;
class QStackedLayout;
class QToolBar;

// Diff Result window (PN-Qt addition): two documents side by side, rows
// aligned with spacer rows, removed lines red (left), added green (right),
// changed lines yellow with the changed words stronger. Both sides are
// editable copies; differences are recomputed while typing.
//
// Two views: side by side, or overlaid (the two sides on top of each other
// in one pane, the top one semi-transparent; left red, right green, so a
// changed row blends to yellow). Only the top side takes input when overlaid.
//
// The commands (next/previous change, copy left/right, options, export,
// save) are MainWindow commands ("diff.*") acting on the active Diff window.
class DiffWindow : public QMdiSubWindow {
    Q_OBJECT
public:
    enum SideIndex { Left = 0, Right = 1 };
    enum class ViewMode { SideBySide, Overlay };

    // One side: where the text came from and how to save it back.
    struct Source {
        QString title;                     // shown above the side
        QString path;                      // file, if any
        QByteArray utf8;
        TextFile::Encoding encoding = TextFile::Encoding::Utf8;
        TextFile::Eol eol = TextFile::platformEol();
        QString schemeName;                // empty: from the path, or the other side
        QPointer<EditorChild> editor;      // open document it was copied from
        QString readOnlyReason;            // non-empty: the side cannot be changed
        // SHA-1 of the document text / the file's bytes when it was compared:
        // saving refuses to write over a source that changed since then.
        QByteArray stamp;
    };
    static Source fromFile(const QString &path, QString *error);
    static Source fromEditor(EditorChild *e);
    static Source fromSavedVersion(EditorChild *e, QString *error);   // the file on disk
    static Source fromText(const QString &title, const QByteArray &utf8);   // e.g. the clipboard

    DiffWindow(const Source &left, const Source &right, QWidget *parent = nullptr);

    EditorView *view(int side) const { return m_sides[side].view; }
    const Source &source(int side) const { return m_sides[side].source; }
    int activeSide() const { return m_active; }
    QToolBar *toolBar() const { return m_toolbar; }
    OverviewBar *overviewBar() const { return m_overview; }

    const std::vector<LineDiff::Row> &rows() const { return m_rows; }
    int changeCount() const { return int(m_hunks.size()); }
    int addedLines() const { return m_added; }
    int removedLines() const { return m_removed; }
    QString summary() const;

    // The change at the caret of the active side, or -1.
    int currentChange() const;
    void nextChange();
    void previousChange();
    void goToChange(int index);

    // Copies the current change (or all) from one side to the other.
    bool canCopyTo(int side, QString *reason) const;
    void copyChangeTo(int side);
    void copyAllTo(int side);

    bool ignoreWhitespace() const { return m_ignoreWhitespace; }
    bool ignoreCase() const { return m_ignoreCase; }
    void setIgnoreWhitespace(bool on);
    void setIgnoreCase(bool on);
    void swapSides();

    // View mode; the last one chosen is remembered for new Diff windows.
    ViewMode viewMode() const { return m_mode; }
    void setViewMode(ViewMode mode);
    int topSide() const { return m_top; }     // overlay: the side on top
    void flipOverlay();                       // overlay: the other side on top
    int transparency() const { return m_transparency; }
    void setTransparency(int percent);        // 0..90, of the top side; remembered
    // Adds the transparency slider to the window's toolbar (shown while overlaid).
    void addTransparencyControl();

    QByteArray unifiedDiff() const;

    bool isModified(int side) const;
    // Saves a side back where it came from: an open document gets the text
    // (one undo step) and is saved, a file is written in its encoding.
    bool canSave(int side, QString *reason) const;
    bool save(int side, QString *error);
    // The side Save acts on: the one with the caret if it has changes,
    // else the other one if that has.
    int saveTarget() const;

    void recompare();

signals:
    void stateChanged();   // differences, options, modified state, active side

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Side {
        Source source;
        EditorView *view = nullptr;
        QLabel *label = nullptr;
        QWidget *panel = nullptr;
        QWidget *filler = nullptr;   // paints the spacer rows
    };
    void setupView(int side);
    void connectView(int side);
    void applyStyles();
    void updateLabels();
    void updateTitle();
    void scrolled(int side);
    void applyTransparency();
    void updateOverview();
    QList<QByteArray> lines(int side) const;

    Side m_sides[2];
    int m_active = Right;
    QToolBar *m_toolbar;
    QLabel *m_status;
    QSplitter *m_splitter;
    QWidget *m_stage;             // overlay view: header + stacked views
    QWidget *m_stageHeader;
    QStackedLayout *m_stack;
    QSlider *m_slider = nullptr;
    OverviewBar *m_overview;
    QAction *m_sliderAction = nullptr;
    ViewMode m_mode = ViewMode::SideBySide;
    int m_top = Right;
    int m_transparency = 50;
    QColor m_overlayAdded, m_overlayRemoved;
    QTimer m_rediffTimer;
    std::vector<LineDiff::Row> m_rows;
    std::vector<LineDiff::Hunk> m_hunks;
    DiffLayout::Layout m_layout;
    int m_added = 0;
    int m_removed = 0;
    bool m_ignoreWhitespace = false;
    bool m_ignoreCase = false;
    bool m_syncing = false;
};
