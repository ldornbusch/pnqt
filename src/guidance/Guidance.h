#pragma once

#include <QDialog>
#include <QFrame>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>

class MainWindow;
class QAction;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QTimer;
class QToolButton;
class QVariantAnimation;

// "Show me how" (instruction mode): highlights real UI elements with
// numbered steps. Used by Help > Show Me How... (search a command, setting
// or pane, then follow the steps) and by the MCP tools highlight_ui /
// show_steps, so an assistant can point at things or do them while the
// user watches.
//
// Target ids:
//   command:<id>   a menu command / toolbar button (edit.line.duplicate)
//   setting:<id>   an option in Tools > Options (editor.tabWidth)
//   pane:<name>    a docking pane (dock.output, "Output", output)
//   menu:<path>    a menu by its titles ("Window", "View/Windows")
//   widget:<name>  any widget by object name (status.mcp, focus.exit)
//   option:<id>    the control of an option in the open Options dialog
// A bare id is tried as command, setting, then pane.
//
// Drawing happens only inside our own windows (the main window, its
// menus and dialogs), so it works the same on Wayland.
namespace Guidance {

// Who started a walk-through. One an assistant started (over MCP) says so
// in its bubble, and cannot point at the options that decide what an
// assistant may do (Tools > Options > MCP Server).
enum class Source { User, Assistant };

struct Step {
    QString target;
    QString text;   // empty: generated ("Open the Window menu")
};

// Something the guide can point at (Help > Show Me How..., list_ui_elements).
struct Element {
    QString id;      // target id
    QString title;   // "Tile Horizontally", "Tab width"
    QString where;   // "Window > Tile Horizontally", "Options > Editor > Defaults"
    QString kind;    // command, setting, pane
    QStringList keywords;
};

// The highlight around the target (inside one window; mouse events pass
// through to the real UI).
class Ring : public QWidget {
    Q_OBJECT
public:
    explicit Ring(QWidget *host);
    void setTarget(const QRect &rect);   // host coordinates
    QRect target() const { return m_target; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QRect m_target;
    QVariantAnimation *m_pulse;
    qreal m_phase = 0;
};

// The numbered bubble with the step text and Back / Next / Close.
class Callout : public QFrame {
    Q_OBJECT
public:
    explicit Callout(QWidget *host);
    void setStep(int index, int count, const QString &text, bool canGoBack, bool needsNext);
    // A line above the text that says the assistant is showing this.
    void setFromAssistant(bool on);
    bool isFromAssistant() const;
    void placeNear(const QRect &target);   // host coordinates
    QString text() const;

signals:
    void back();
    void next();
    void close();

private:
    QLabel *m_badge;
    QLabel *m_from;
    QLabel *m_text;
    QToolButton *m_back;
    QPushButton *m_next;
};

class Guide : public QObject {
    Q_OBJECT
public:
    explicit Guide(MainWindow *window);
    ~Guide() override;

    // The steps for one target: a menu command becomes "open the menu" ...
    // "choose the item" (or one step on a visible toolbar button); a
    // setting becomes "Tools > Options" + its control; a hidden pane
    // first shows how to open it. Empty with `error` if unknown.
    QList<Step> expand(const QString &target, const QString &text, QString *error) const;
    // Starts a walk-through (steps are expanded). With `perform` the guide
    // does each step itself after showing it (commands are triggered,
    // Options is opened); otherwise the user follows and the guide moves on
    // when they do the step (or click Next).
    bool start(const QList<Step> &steps, bool perform, QString *error, Source source = Source::User);
    // A target (as expand returns it) an assistant may not point at.
    static bool offLimits(const QString &target);
    void stop();
    bool isActive() const { return m_index >= 0; }
    int current() const { return m_index; }
    int count() const { return int(m_steps.size()); }
    QList<Step> steps() const { return m_steps; }
    void next();
    void back();
    // For tests: the highlighted rectangle in global coordinates, the callout.
    QRect highlightedRect() const;
    Callout *callout() const { return m_callout; }

    QList<Element> elements() const;
    // "Window > Tile Horizontally" for a command in the menus ("" if none).
    QString menuPath(QAction *action) const;

signals:
    void stepChanged(int index);
    void finished(bool completed);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Resolved {
        QPointer<QWidget> widget;   // highlight this widget (or `rect` in it)
        QRect rect;                 // widget coordinates; null = whole widget
        QPointer<QAction> action;   // the command (advance when triggered)
        QPointer<QMenu> menu;       // menu: advance when it opens; or the menu holding `action`
        QString optionId;
        bool menuTitle = false;     // `menu` is opened from this widget's title/item
    };
    Resolved resolve(const QString &target) const;
    QList<QMenu *> menuChain(QAction *action) const;   // outermost first
    QString defaultText(const QString &target) const;
    void showStep();
    void refresh();
    void performStep();
    void disconnectStep();
    void setHost(QWidget *host);

    MainWindow *m_window;
    QList<Step> m_steps;
    int m_index = -1;
    bool m_perform = false;
    Source m_source = Source::User;
    QPointer<QWidget> m_host;
    QPointer<Ring> m_ring;
    QPointer<Callout> m_callout;
    QTimer *m_timer;
    QTimer *m_performTimer;
    QList<QMetaObject::Connection> m_stepConnections;
};

// Help > Show Me How...: search commands, settings and panes; Enter starts
// the guide for the chosen one.
class ShowMeHowDialog : public QDialog {
    Q_OBJECT
public:
    ShowMeHowDialog(Guide *guide, QWidget *parent);
    QLineEdit *searchBox() const { return m_search; }
    QListWidget *list() const { return m_list; }

private:
    void filter(const QString &text);
    void choose();
    Guide *m_guide;
    QList<Element> m_elements;
    QLineEdit *m_search;
    QListWidget *m_list;
};

} // namespace Guidance
