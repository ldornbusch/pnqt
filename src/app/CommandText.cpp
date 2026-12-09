#include "app/CommandText.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QMainWindow>
#include <QWidget>

namespace CommandText {

namespace {

class Updater : public QObject {
public:
    Updater(QWidget *w, std::function<void()> update) : QObject(w), m_update(std::move(update))
    {
        m_update();
        w->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip || e->type() == QEvent::Show)
            m_update();
        return false;
    }

private:
    std::function<void()> m_update;
};

} // namespace

QString shortcut(const QString &id)
{
    // Commands are QActions named by their id, children of the main window.
    for (QWidget *top : QApplication::topLevelWidgets())
        if (qobject_cast<QMainWindow *>(top))
            if (auto *a = top->findChild<QAction *>(id, Qt::FindDirectChildrenOnly))
                return a->shortcut().toString(QKeySequence::NativeText);
    return {};
}

QString suffix(const QStringList &ids)
{
    QStringList keys;
    for (const QString &id : ids)
        if (const QString k = shortcut(id); !k.isEmpty())
            keys << k;
    return keys.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(keys.join(QStringLiteral(" / ")));
}

void keepUpdated(QWidget *w, std::function<void()> update)
{
    new Updater(w, std::move(update));
}

void keepToolTip(QWidget *w, std::function<QString()> make)
{
    keepUpdated(w, [w, make = std::move(make)] { w->setToolTip(make()); });
}

} // namespace CommandText
