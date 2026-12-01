#include "schemes/ThemeManager.h"

#include "app/WindowFrame.h"

#include "schemes/SchemeRegistry.h"
#include "schemes/Theme.h"
#include "settings/Settings.h"

#include <QApplication>
#include <QPainter>
#include <QProxyStyle>
#include <QStyleOption>
#include <QEvent>
#include <QWidget>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

#if defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#endif

namespace {

const char kModeKey[] = "view/night_mode";
const char kLightKey[] = "view/light_theme";
const char kNightKey[] = "view/night_theme";

QString modeToString(ThemeManager::Mode m)
{
    switch (m) {
    case ThemeManager::Mode::Light: return QStringLiteral("light");
    case ThemeManager::Mode::Night: return QStringLiteral("night");
    case ThemeManager::Mode::FollowSystem: break;
    }
    return QStringLiteral("system");
}

ThemeManager::Mode modeFromString(const QString &s)
{
    if (s == QLatin1String("light")) return ThemeManager::Mode::Light;
    if (s == QLatin1String("night")) return ThemeManager::Mode::Night;
    return ThemeManager::Mode::FollowSystem;
}

#if defined(Q_OS_LINUX) && QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
// org.freedesktop.appearance color-scheme: 0 = no preference, 1 = dark, 2 = light.
const char kPortalService[] = "org.freedesktop.portal.Desktop";
const char kPortalPath[] = "/org/freedesktop/portal/desktop";
const char kPortalIface[] = "org.freedesktop.portal.Settings";

QVariant unwrap(QVariant v)
{
    while (v.canConvert<QDBusVariant>() && v.userType() == qMetaTypeId<QDBusVariant>())
        v = v.value<QDBusVariant>().variant();
    return v;
}

int portalColorScheme()
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return -1;
    for (const char *method : {"ReadOne", "Read"}) {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QLatin1String(kPortalService), QLatin1String(kPortalPath),
            QLatin1String(kPortalIface), QLatin1String(method));
        msg << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("color-scheme");
        const QDBusMessage reply = bus.call(msg, QDBus::Block, 300);
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty())
            return unwrap(reply.arguments().constFirst()).toInt();
    }
    return -1;
}

// Receives the portal's SettingChanged signal.
class PortalWatcher : public QObject {
    Q_OBJECT
public:
    explicit PortalWatcher(QObject *parent) : QObject(parent)
    {
        QDBusConnection::sessionBus().connect(
            QLatin1String(kPortalService), QLatin1String(kPortalPath),
            QLatin1String(kPortalIface), QStringLiteral("SettingChanged"), this,
            SLOT(onSettingChanged(QString, QString, QDBusVariant)));
    }
private slots:
    void onSettingChanged(const QString &ns, const QString &key, const QDBusVariant &value)
    {
        if (ns == QLatin1String("org.freedesktop.appearance")
            && key == QLatin1String("color-scheme"))
            ThemeManager::instance().setSystemPrefersDark(unwrap(value.variant()).toInt() == 1);
    }
};
#endif

} // namespace

ThemeManager &ThemeManager::instance()
{
    static ThemeManager manager;
    return manager;
}

void ThemeManager::init()
{
    QSettings &ini = Settings::ini();
    m_mode = modeFromString(ini.value(kModeKey).toString());
    m_lightTheme = ini.value(kLightKey, QStringLiteral("light")).toString();
    m_nightTheme = ini.value(kNightKey, QStringLiteral("night")).toString();
    m_originalStyle = QApplication::style()->name();
    m_originalPalette = QApplication::palette();
    m_systemDark = detectSystemDark();
    m_initialised = true;
    startSystemWatch();

    connect(&SchemeRegistry::instance(), &SchemeRegistry::reloaded, this, [this] {
        applyChrome();
        emit themeChanged();
    });
    m_lastNight = isNight();
    applyChrome();
    qApp->installEventFilter(this);
}

bool ThemeManager::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Show || event->type() == QEvent::WinIdChange) {
        if (auto *w = qobject_cast<QWidget *>(watched); w && w->isWindow())
            WindowFrame::setDark(w, isNight());
    }
    return QObject::eventFilter(watched, event);
}

void ThemeManager::setThemeNames(const QString &light, const QString &night)
{
    if (light == m_lightTheme && night == m_nightTheme)
        return;
    m_lightTheme = light;
    m_nightTheme = night;
    applyChrome();
    emit themeChanged();
}

void ThemeManager::setMode(Mode mode)
{
    m_mode = mode;
    Settings::ini().setValue(kModeKey, modeToString(mode));
    if (isNight() != m_lastNight) {
        m_lastNight = isNight();
        applyChrome();
        emit themeChanged();
    }
}

bool ThemeManager::isNight() const
{
    switch (m_mode) {
    case Mode::Light: return false;
    case Mode::Night: return true;
    case Mode::FollowSystem: break;
    }
    return m_systemDark;
}

const Theme *ThemeManager::currentTheme() const
{
    const SchemeRegistry &reg = SchemeRegistry::instance();
    const QString wanted = isNight() ? m_nightTheme : m_lightTheme;
    if (const Theme *t = reg.theme(wanted))
        return t;
    if (const Theme *t = reg.theme(isNight() ? QStringLiteral("night") : QStringLiteral("light")))
        return t;
    // No theme files at all: a static built-in default.
    static const Theme fallback;
    return &fallback;
}

void ThemeManager::setSystemPrefersDark(bool dark)
{
    if (dark == m_systemDark)
        return;
    m_systemDark = dark;
    if (isNight() != m_lastNight) {
        m_lastNight = isNight();
        applyChrome();
        emit themeChanged();
    }
}

namespace {

// Fusion with separators that can be seen on a dark palette: Fusion mixes
// them from 90 % window colour, which nearly vanishes at night. Only the
// separator lines change; everything else is Fusion.
class ChromeStyle : public QProxyStyle {
public:
    explicit ChromeStyle(const QColor &separator)
        : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))), m_separator(separator)
    {
    }
    void setSeparator(const QColor &c) { m_separator = c; }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override
    {
        QProxyStyle::drawControl(element, option, painter, widget);
        const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
        if (element == CE_MenuItem && item && item->menuItemType == QStyleOptionMenuItem::Separator
            && item->text.isEmpty()) {
            // Over Fusion's own line (same place: 5 px margins, centre row).
            const int margin = 5;
            const QRect r = item->rect;
            painter->save();
            painter->setPen(colour(option));
            painter->drawLine(r.left() + margin, r.center().y(), r.right() - margin, r.center().y());
            painter->restore();
        }
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override
    {
        if (element != PE_IndicatorToolBarSeparator)
            return QProxyStyle::drawPrimitive(element, option, painter, widget);
        // One line instead of Fusion's dark/light pair.
        const int margin = 6;
        const QRect r = option->rect;
        painter->save();
        painter->setPen(colour(option));
        if (option->state & State_Horizontal) {
            const int x = r.left() + r.width() / 2;
            painter->drawLine(x, r.top() + margin, x, r.bottom() - margin);
        } else {
            const int y = r.top() + r.height() / 2;
            painter->drawLine(r.left() + margin, y, r.right() - margin, y);
        }
        painter->restore();
    }

private:
    QColor colour(const QStyleOption *option) const
    {
        if (m_separator.isValid())
            return m_separator;
        // No colour in the theme: a third of the way from window to text.
        const QColor w = option->palette.color(QPalette::Window);
        const QColor t = option->palette.color(QPalette::WindowText);
        return QColor((w.red() * 2 + t.red()) / 3, (w.green() * 2 + t.green()) / 3, (w.blue() * 2 + t.blue()) / 3);
    }

    QColor m_separator;
};

} // namespace

void ThemeManager::applyChrome()
{
    if (!m_initialised)
        return;
    const Theme *theme = currentTheme();
    if (theme->palette) {
        // A themed palette needs Fusion: native styles ignore most palette
        // roles (ChromeStyle: Fusion with visible separators).
        if (auto *chrome = dynamic_cast<ChromeStyle *>(QApplication::style()))
            chrome->setSeparator(theme->separator);
        else
            QApplication::setStyle(new ChromeStyle(theme->separator));
        QApplication::setPalette(*theme->palette);
    } else {
        if (QApplication::style()->name() != m_originalStyle)
            QApplication::setStyle(QStyleFactory::create(m_originalStyle));
        QApplication::setPalette(m_originalPalette);
    }
    const bool dark = isNight();
    for (QWidget *w : QApplication::topLevelWidgets())
        WindowFrame::setDark(w, dark);
}

bool ThemeManager::detectSystemDark() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const Qt::ColorScheme cs = QGuiApplication::styleHints()->colorScheme();
    if (cs != Qt::ColorScheme::Unknown)
        return cs == Qt::ColorScheme::Dark;
#elif defined(Q_OS_LINUX)
    const int portal = portalColorScheme();
    if (portal == 1)
        return true;
    if (portal == 2)
        return false;
#elif defined(Q_OS_WIN)
    QSettings personalize(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat);
    if (personalize.contains(QStringLiteral("AppsUseLightTheme")))
        return personalize.value(QStringLiteral("AppsUseLightTheme")).toInt() == 0;
#endif
    // Last resort: a dark platform palette means a dark desktop.
    return m_originalPalette.color(QPalette::Window).lightness() < 128;
}

void ThemeManager::startSystemWatch()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
            [this](Qt::ColorScheme cs) {
                if (cs != Qt::ColorScheme::Unknown)
                    setSystemPrefersDark(cs == Qt::ColorScheme::Dark);
            });
#elif defined(Q_OS_LINUX)
    new PortalWatcher(this);
#endif
}

#if defined(Q_OS_LINUX) && QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
#include "ThemeManager.moc"
#endif
