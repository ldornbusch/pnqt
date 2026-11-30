#pragma once

#include "editor/TextFile.h"

#include <QMdiSubWindow>
#include <QString>

class ScintillaEditBase;
struct Scheme;

// One document window in the MDI area: a Scintilla editor plus the file it
// came from (path, encoding, line endings) and its scheme.
class EditorChild : public QMdiSubWindow {
    Q_OBJECT
public:
    explicit EditorChild(QWidget *parent = nullptr);
    ~EditorChild() override;

    ScintillaEditBase *editor() const { return m_sci; }

    // Loads a file; picks the scheme from the file name.
    bool load(const QString &path, QString *error);
    // Writes to path, keeping encoding and line endings. On success the
    // document belongs to path and is unmodified.
    bool saveTo(const QString &path, QString *error);
    // File > Save / Save As with dialogs and error messages.
    // Return false if the user cancelled or saving failed.
    bool save();
    bool saveAs();

    QString filePath() const { return m_path; }
    bool isUntitled() const { return m_path.isEmpty(); }
    QString displayName() const;   // file name or "<new N>"
    bool isModified() const;

    // Stored by name: schemes are reloaded when their files change.
    QString schemeName() const { return m_schemeName; }
    const Scheme *scheme() const;
    void setScheme(const QString &name);

    TextFile::Encoding encoding() const { return m_encoding; }
    void setEncoding(TextFile::Encoding enc);   // takes effect on next save
    TextFile::Eol eol() const { return m_eol; }

    // Line/column (1-based) of the caret.
    int caretLine() const;
    int caretColumn() const;

    // Asks to save if modified. Returns false if the user cancelled.
    bool maybeSave();

signals:
    // Title, modified flag, caret, scheme or encoding changed.
    void stateChanged();
    // The document was saved under a (possibly new) path.
    void saved(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void setupEditor();
    void applyStyles();
    void updateTitle();
    void updateLineNumberWidth();

    ScintillaEditBase *m_sci;
    QString m_path;
    QString m_schemeName;
    TextFile::Encoding m_encoding = TextFile::Encoding::Utf8;
    TextFile::Eol m_eol = TextFile::platformEol();
    int m_untitledNumber = 0;
    int m_lineNumberDigits = 0;
};
