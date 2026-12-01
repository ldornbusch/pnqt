#pragma once

#include "features/FileReplace.h"
#include "features/FileSearch.h"

#include <QAbstractTableModel>
#include <QDockWidget>
#include <QJsonObject>
#include <QHeaderView>
#include <QPointer>

class QLabel;
class QToolButton;
class QTreeView;

// Rows of the Find Results pane: one per matching line (PN: File, Line, Text).
class FindResultsModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { FileColumn, LineColumn, TextColumn, ColumnCount };
    enum Role { RangesRole = Qt::UserRole + 1, PathRole, LineRole, MarkColourRole };

    using QAbstractTableModel::QAbstractTableModel;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    // Folder searched: the File column shows paths relative to it.
    void setBaseFolder(const QString &folder) { m_base = folder; }
    QString baseFolder() const { return m_base; }
    void clear();
    void append(const QVector<FileSearch::Match> &matches);
    const FileSearch::Match &match(int row) const { return m_rows.at(row); }
    // "file(line): text", like a compiler message, for copying.
    QString lineText(int row) const;

private:
    struct Row : FileSearch::Match {
        int trimmed = 0;   // leading whitespace removed from the displayed text
    };
    QVector<Row> m_rows;
    QString m_base;
};

// Replace in Files preview: files with their changes (before / after), each
// with a tick box; ticking a file ticks all its changes.
class ReplacePreviewModel : public QAbstractItemModel {
    Q_OBJECT
public:
    enum Column { WhereColumn, BeforeColumn, AfterColumn, ColumnCount };

    using QAbstractItemModel::QAbstractItemModel;
    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setBaseFolder(const QString &folder) { m_base = folder; }
    void clear();
    void append(const FileSearch::FileChanges &changes);
    int total() const;
    int ticked() const;
    Qt::CheckState allState() const;
    void setAllTicked(bool on);
    // The ticked changes, per file.
    QVector<FileReplace::Selection> selections() const;
    // File and change of a row (change -1 for a file row).
    QPair<int, int> position(const QModelIndex &index) const;
    const FileSearch::FileChanges &file(int i) const { return m_files.at(i).data; }
    QString rowText(const QModelIndex &index) const;

signals:
    void tickedChanged();

private:
    struct File {
        FileSearch::FileChanges data;
        QVector<bool> ticked;
    };
    QString displayPath(const QString &path) const;
    static int indent(const FileSearch::Change &c);
    QVector<File> m_files;
    QString m_base;
};

// Header with a tick box in the first column that ticks or unticks every
// change of the Replace in Files preview (shown only for the preview).
class TickAllHeader : public QHeaderView {
    Q_OBJECT
public:
    explicit TickAllHeader(QWidget *parent = nullptr);
    void setPreview(ReplacePreviewModel *model);   // nullptr: plain header
    QRect checkBoxRect() const;

protected:
    void paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const override;
    void mousePressEvent(QMouseEvent *event) override;
    bool event(QEvent *event) override;

private:
    QRect checkBoxRect(const QRect &section) const;
    QPointer<ReplacePreviewModel> m_preview;
};

// PN's Find Results pane (View > Find Results, Alt+F8): results of Find in
// Files. Double-click or Enter opens the file at the match.
class FindResultsPane : public QDockWidget {
    Q_OBJECT
public:
    explicit FindResultsPane(QWidget *parent = nullptr);

    FileSearch::Searcher *searcher() const { return m_searcher; }
    FindResultsModel *model() const { return m_model; }
    ReplacePreviewModel *previewModel() const { return m_preview; }
    // The request of the current Replace in Files preview.
    const FileSearch::Request &previewRequest() const { return m_request; }
    bool isPreview() const { return m_request.preview; }
    QTreeView *view() const { return m_view; }
    QString statusText() const;

    // Starts a search (or a Replace in Files preview); earlier results are cleared.
    void start(const FileSearch::Request &request);
    // Session restore (Options > General > Session > Restore Find Results):
    // the results of a finished Find in Files (not a replace preview), at
    // most `limit` matches; restoreResults shows them again.
    QJsonObject saveResults(int limit = 5000) const;
    void restoreResults(const QJsonObject &json);
    // After Replace Selected: the preview is done, show what happened.
    void showReplaceOutcome(const QString &text, const QStringList &skipped);

signals:
    // Open `file` and select the match: 1-based lines, columns in UTF-16
    // units of the line text.
    void openRequested(const QString &file, int line, int column, int endLine, int endColumn);
    // Summary line, for the status bar.
    void message(const QString &text);
    // The Replace Selected button.
    void replaceSelectedRequested();
    // Context menu "Compare": results from two files are selected.
    void compareRequested(const QString &left, const QString &right);

private:
    void activate(const QModelIndex &index);
    void copy(bool all);
    void showContextMenu(const QPoint &pos);
    void setStatus(const QString &text);
    void updateReplaceButton();

    FileSearch::Searcher *m_searcher;
    FindResultsModel *m_model;
    ReplacePreviewModel *m_preview;
    FileSearch::Request m_request;
    QToolButton *m_replace;
    QTreeView *m_view;
    TickAllHeader *m_header;
    QLabel *m_status;
    QToolButton *m_stop;
    QToolButton *m_clear;
    QString m_findText;
};
