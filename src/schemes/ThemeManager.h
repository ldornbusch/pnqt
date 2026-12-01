#pragma once

#include <QObject>
#include <QPalette>
#include <QString>

struct Theme;

// Night mode: picks the light or night theme, follows the OS colour scheme
// when asked to, and switches the Qt palette/style of the window chrome.
class ThemeManager : public QObject {
    Q_OBJECT
public:
    enum class Mode { FollowSystem, Light, Night };

    static ThemeManager &instance();

    // Reads the saved mode and applies it. Call once after QApplication and
    // SchemeRegistry are set up.
    void init();

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);          // saved to settings
    bool isNight() const;             // effective state
    bool systemPrefersDark() const { return m_systemDark; }

    // Theme for the current state; never null after init().
    const Theme *currentTheme() const;
    QString lightThemeName() const { return m_lightTheme; }
    QString nightThemeName() const { return m_nightTheme; }
    // Options > Fonts and Colours (the settings are written by the caller).
    void setThemeNames(const QString &light, const QString &night);

    // Called by the platform watcher when the OS colour scheme changes.
    void setSystemPrefersDark(bool dark);

protected:
    // Gives each top-level window a dark/light title bar when it is shown.
    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    // Effective theme changed (mode, OS setting or theme files reloaded).
    void themeChanged();

private:
    ThemeManager() = default;
    void applyChrome();
    void startSystemWatch();
    bool detectSystemDark() const;

    Mode m_mode = Mode::FollowSystem;
    bool m_systemDark = false;
    bool m_lastNight = false;
    QString m_lightTheme = QStringLiteral("light");
    QString m_nightTheme = QStringLiteral("night");
    QString m_originalStyle;
    QPalette m_originalPalette;
    bool m_initialised = false;
};
