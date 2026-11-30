#pragma once

#include "features/LineDiff.h"

#include <ScintillaEditBase.h>

#include <QObject>
#include <QPointer>
#include <QTimer>

class EditorChild;
class EditorView;
class ScintillaEditBase;

// Window overlay (PN-Qt addition, a showcase for real MDI): two editor
// windows lie exactly on top of each other, the top one semi-transparent.
// A line diff aligns them row for row (spacer rows where one side has
// nothing) and colours the differences: lines only in the primary ("your")
// document green, lines only in the secondary red. Changed lines share a row,
// so green over red blends to dark yellow/orange.
//
// Size, position, scrolling and zoom are linked; the diff is redone shortly
// after every edit.
class OverlaySession : public QObject {
    Q_OBJECT
public:
    // `primary` goes on top of `secondary`. Ends any overlay either is in.
    static OverlaySession *start(EditorChild *primary, EditorChild *secondary);

    EditorChild *primary() const { return m_primary; }
    EditorChild *secondary() const { return m_secondary; }
    EditorChild *partnerOf(const EditorChild *e) const;
    EditorChild *top() const { return m_top; }

    int transparency() const { return m_transparency; }
    void setTransparency(int percent);   // applies to the top window
    void swap();                         // the other window goes on top
    void nextDifference();
    void previousDifference();
    int differenceCount() const { return m_hunks; }
    // Green/red line backgrounds on or off (alignment stays). Remembered.
    bool diffColours() const { return m_colours; }
    void setDiffColours(bool on);

    // Hooks called by EditorChild.
    void viewScrolled(EditorChild *source);
    void geometryChanged(EditorChild *source);
    void zoomChanged(EditorChild *source, int zoom);
    void scheduleRediff();               // after an edit

public slots:
    void stop();

signals:
    void changed();   // diff count, top window, transparency
    void stopped();

private:
    OverlaySession(EditorChild *primary, EditorChild *secondary);
    void rediff();
    void applyDiffColours();
    void applyChrome(EditorChild *e, bool overlay);
    void activated(EditorChild *e);   // brought to the front by the user
    void keepStacked();
    void saveSelections(EditorChild *e);
    void restoreSelections();
    void setRow(int row);
    int rowOf(EditorChild *e) const;
    int leadOf(const EditorChild *e) const { return e == m_primary ? m_leadPrimary : m_leadSecondary; }
    void moveToDifference(bool forward);

    QPointer<EditorChild> m_primary;
    QPointer<EditorChild> m_secondary;
    QPointer<EditorChild> m_top;
    std::vector<LineDiff::Row> m_rows;
    int m_leadPrimary = 0;
    int m_leadSecondary = 0;
    int m_hunks = 0;
    std::vector<int> m_rowOfPrimaryLine;
    std::vector<int> m_rowOfSecondaryLine;
    std::vector<int> m_hunkRows;   // first row of each block of differences
    int m_transparency = 50;
    bool m_colours = true;
    bool m_syncing = false;
    QTimer m_rediffTimer;
    // Selections hidden during the overlay, restored on stop():
    // per view, (caret, anchor) of each selection, main selection first.
    struct SavedSelection {
        QPointer<ScintillaEditBase> view;
        std::vector<std::pair<sptr_t, sptr_t>> ranges;
    };
    std::vector<SavedSelection> m_savedSelections;
};
