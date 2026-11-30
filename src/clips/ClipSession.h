#pragma once

#include "clips/TextClips.h"

#include <ScintillaEditBase.h>

#include <QObject>
#include <QPointer>

class QKeyEvent;

// What clip variables (PN_*, TM_*) refer to.
struct ClipContext {
    QString filePath;
    int line = 0;          // 1-based
    int column = 0;        // 1-based
    QString word;
    QString lineText;
    QString selectedText;
    QString projectFile, projectName, groupFile, groupName;
    bool useTabs = true;
    int tabSize = 4;
};
TextClips::Variables clipVariables(const ClipContext &ctx);

// An inserted clip with fields: boxes around the fields, Tab / Shift+Tab
// move between them, typing in a field updates its mirrors. Ends at $0, on
// Esc, on undo, or when the caret leaves the fields.
class ClipSession : public QObject {
    Q_OBJECT
public:
    struct Field {
        int number = 0;
        sptr_t start = 0, end = 0;   // bytes
        bool mirror = false;
    };

    // Replaces [start, end) with the expanded clip (one undo step) and, if
    // it has fields, starts a session on the first one (returned).
    static ClipSession *insert(ScintillaEditBase *sci, const TextClips::Clip &clip, const TextClips::Variables &vars,
                               sptr_t start, sptr_t end);
    // The running session of a view, if any.
    static ClipSession *active(ScintillaEditBase *sci);

    // Tab, Shift+Tab, Esc while a session runs. True if handled.
    bool handleKey(QKeyEvent *event);
    void next();
    void previous();
    void finish();

    const std::vector<Field> &fields() const { return m_fields; }
    int currentNumber() const { return m_current; }
    sptr_t finalPosition() const { return m_final.start; }
    QString fieldText(const Field &f) const;

signals:
    void finished();

private:
    ClipSession(ScintillaEditBase *sci, std::vector<Field> fields, Field final, Field range);
    void select(int number);
    std::vector<int> numbers() const;
    Field *master(int number);
    void modified(int type, sptr_t position, sptr_t length);
    void syncMirrors();
    void caretMoved();
    void draw();

    QPointer<ScintillaEditBase> m_sci;
    std::vector<Field> m_fields;
    Field m_final;                 // $0 (zero length)
    Field m_range;                 // the whole inserted clip
    int m_current = 0;
    int m_growing = -1;            // index of the field an edit at its edge extends
    bool m_internal = false;       // our own edits/selection changes
    bool m_syncPending = false;
    bool m_done = false;
};
