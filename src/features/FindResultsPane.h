#pragma once

#include "features/FileSearch.h"

#include <QAbstractTableModel>
#include <QDockWidget>

class QLabel;
class QToolButton;
class QTreeView;

// Rows of the Find Results pane: one per matching line (PN: File, Line, Text).
class FindResultsModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { FileColumn, LineColumn, TextColumn, ColumnCount };
    enum Role { RangesRole = Qt::UserRole + 1, PathRole, LineRole };

    using QAbstractTableModel::QAbstractTableModel;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    // Folder searched: the File column shows paths relative to it.
    void setBaseFolder(const QString &folder) { m_base = folder; }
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

// PN's Find Results pane (View > Find Results, Alt+F8): results of Find in
// Files. Double-click or Enter opens the file at the match.
class FindResultsPane : public QDockWidget {
    Q_OBJECT
public:
    explicit FindResultsPane(QWidget *parent = nullptr);

    FileSearch::Searcher *searcher() const { return m_searcher; }
    FindResultsModel *model() const { return m_model; }
    QTreeView *view() const { return m_view; }
    QString statusText() const;

    // Starts a search; earlier results are cleared.
    void start(const FileSearch::Request &request);

signals:
    // Open `file` and select the match: 1-based lines, columns in UTF-16
    // units of the line text.
    void openRequested(const QString &file, int line, int column, int endLine, int endColumn);
    // Summary line, for the status bar.
    void message(const QString &text);

private:
    void activate(const QModelIndex &index);
    void copy(bool all);
    void showContextMenu(const QPoint &pos);
    void setStatus(const QString &text);

    FileSearch::Searcher *m_searcher;
    FindResultsModel *m_model;
    QTreeView *m_view;
    QLabel *m_status;
    QToolButton *m_stop;
    QToolButton *m_clear;
    QString m_findText;
};
