// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "LiquidGlassStyle.hpp"

#include <QApplication>
#include <QDir>
#include <QDrag>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainterPath>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QRadialGradient>
#include <QScrollBar>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QStandardPaths>
#include <QStyleHints>
#include <QUrl>
#include <QUuid>
#include <QWidget>
#include <QWindow>
#include <algorithm>

#ifdef HAVE_KF6_WINDOWSYSTEM
#include <KWindowEffects>
#endif

#ifdef PLATFORM_WINDOWS
#include <windows.h>
#include <dwmapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "dwmapi.lib")
#endif
#endif

namespace PandaManager {

LiquidGlassManager& LiquidGlassManager::instance()
{
    static LiquidGlassManager inst;
    return inst;
}

LiquidGlassManager::LiquidGlassManager(QObject* parent)
    : QObject(parent)
{
}

const QVector<AccentPreset>& LiquidGlassManager::accentPresets()
{
    static const QVector<AccentPreset> presets = {
        {QStringLiteral("ocean"),    QColor(QStringLiteral("#60cdff")), QColor(QStringLiteral("#0067c0"))},
        {QStringLiteral("emerald"),  QColor(QStringLiteral("#4ade80")), QColor(QStringLiteral("#0f7b3e"))},
        {QStringLiteral("amethyst"), QColor(QStringLiteral("#c084fc")), QColor(QStringLiteral("#7c3aed"))},
        {QStringLiteral("amber"),    QColor(QStringLiteral("#fbbf24")), QColor(QStringLiteral("#b45309"))},
        {QStringLiteral("rose"),     QColor(QStringLiteral("#fb7185")), QColor(QStringLiteral("#be123c"))},
        {QStringLiteral("graphite"), QColor(QStringLiteral("#94a3b8")), QColor(QStringLiteral("#475569"))},
    };
    return presets;
}

void LiquidGlassManager::init()
{
    QSettings settings;
    const int modeInt = settings.value(QStringLiteral("ui/themeMode"), 0).toInt();
    m_themeMode = (modeInt >= 0 && modeInt <= 2) ? static_cast<ThemeMode>(modeInt) : ThemeMode::Auto;
    m_enabled = settings.value(QStringLiteral("ui/liquidGlass"), true).toBool();
    m_glassOpacity = std::clamp(settings.value(QStringLiteral("ui/glassOpacity"), 82).toInt(), 55, 95);
    m_accentPreset = settings.value(QStringLiteral("ui/accent"), QStringLiteral("ocean")).toString();
    m_animationsEnabled = settings.value(QStringLiteral("ui/animations"), true).toBool();
    m_animDurationMs = std::clamp(settings.value(QStringLiteral("ui/animDuration"), 200).toInt(), 80, 400);
    m_rowDensity = std::clamp(settings.value(QStringLiteral("ui/rowDensity"), 34).toInt(), 26, 48);
    m_iconSize = std::clamp(settings.value(QStringLiteral("ui/iconSize"), 48).toInt(), 32, 72);
    m_confirmDelete = settings.value(QStringLiteral("behavior/confirmDelete"), true).toBool();
    m_startSplit = settings.value(QStringLiteral("behavior/startSplit"), false).toBool();
    m_mcpTcpEnabled = settings.value(QStringLiteral("mcp/tcpEnabled"), false).toBool();
    const int p = settings.value(QStringLiteral("mcp/port"), 47291).toInt();
    m_mcpPort = static_cast<quint16>(std::clamp(p, 1024, 65535));
    m_mcpReadOnly = settings.value(QStringLiteral("mcp/readOnly"), true).toBool();
}

LiquidGlassManager::ThemeMode LiquidGlassManager::themeMode() const { return m_themeMode; }

void LiquidGlassManager::setThemeMode(ThemeMode mode)
{
    if (m_themeMode == mode) return;
    m_themeMode = mode;
    QSettings().setValue(QStringLiteral("ui/themeMode"), static_cast<int>(mode));
    emit appearanceChanged();
}

bool LiquidGlassManager::isEnabled() const { return m_enabled; }

void LiquidGlassManager::setEnabled(bool enabled)
{
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    QSettings().setValue(QStringLiteral("ui/liquidGlass"), m_enabled);
    emit glassChanged(m_enabled);
    emit appearanceChanged();
}

int LiquidGlassManager::glassOpacity() const { return m_glassOpacity; }

void LiquidGlassManager::setGlassOpacity(int percent)
{
    const int clamped = std::clamp(percent, 55, 95);
    if (m_glassOpacity == clamped) return;
    m_glassOpacity = clamped;
    QSettings().setValue(QStringLiteral("ui/glassOpacity"), m_glassOpacity);
    emit appearanceChanged();
}

QString LiquidGlassManager::accentPreset() const { return m_accentPreset; }

void LiquidGlassManager::setAccentPreset(const QString& presetId)
{
    if (m_accentPreset == presetId) return;
    m_accentPreset = presetId;
    QSettings().setValue(QStringLiteral("ui/accent"), m_accentPreset);
    emit appearanceChanged();
}

QColor LiquidGlassManager::accentColor(bool dark) const
{
    for (const auto& p : accentPresets()) {
        if (p.id == m_accentPreset) {
            return dark ? p.darkColor : p.lightColor;
        }
    }
    return dark ? QColor(QStringLiteral("#60cdff")) : QColor(QStringLiteral("#0067c0"));
}

bool LiquidGlassManager::animationsEnabled() const { return m_animationsEnabled; }

void LiquidGlassManager::setAnimationsEnabled(bool enabled)
{
    if (m_animationsEnabled == enabled) return;
    m_animationsEnabled = enabled;
    QSettings().setValue(QStringLiteral("ui/animations"), m_animationsEnabled);
    emit appearanceChanged();
}

int LiquidGlassManager::animationDurationMs() const { return m_animDurationMs; }

void LiquidGlassManager::setAnimationDurationMs(int ms)
{
    const int clamped = std::clamp(ms, 80, 400);
    if (m_animDurationMs == clamped) return;
    m_animDurationMs = clamped;
    QSettings().setValue(QStringLiteral("ui/animDuration"), m_animDurationMs);
    emit appearanceChanged();
}

int LiquidGlassManager::effectiveAnimDuration(int baseMs) const
{
    if (!m_animationsEnabled) return 0;
    return (baseMs * m_animDurationMs) / 200;
}

int LiquidGlassManager::rowDensity() const { return m_rowDensity; }

void LiquidGlassManager::setRowDensity(int px)
{
    const int clamped = std::clamp(px, 26, 48);
    if (m_rowDensity == clamped) return;
    m_rowDensity = clamped;
    QSettings().setValue(QStringLiteral("ui/rowDensity"), m_rowDensity);
    emit appearanceChanged();
}

int LiquidGlassManager::iconSize() const { return m_iconSize; }

void LiquidGlassManager::setIconSize(int px)
{
    const int clamped = std::clamp(px, 32, 72);
    if (m_iconSize == clamped) return;
    m_iconSize = clamped;
    QSettings().setValue(QStringLiteral("ui/iconSize"), m_iconSize);
    emit appearanceChanged();
}

bool LiquidGlassManager::confirmDelete() const { return m_confirmDelete; }

void LiquidGlassManager::setConfirmDelete(bool confirm)
{
    if (m_confirmDelete == confirm) return;
    m_confirmDelete = confirm;
    QSettings().setValue(QStringLiteral("behavior/confirmDelete"), m_confirmDelete);
}

bool LiquidGlassManager::startSplit() const { return m_startSplit; }

void LiquidGlassManager::setStartSplit(bool split)
{
    if (m_startSplit == split) return;
    m_startSplit = split;
    QSettings().setValue(QStringLiteral("behavior/startSplit"), m_startSplit);
}

bool LiquidGlassManager::mcpTcpEnabled() const { return m_mcpTcpEnabled; }

void LiquidGlassManager::setMcpTcpEnabled(bool enabled)
{
    if (m_mcpTcpEnabled == enabled) return;
    m_mcpTcpEnabled = enabled;
    QSettings().setValue(QStringLiteral("mcp/tcpEnabled"), m_mcpTcpEnabled);
    emit mcpConfigChanged();
}

quint16 LiquidGlassManager::mcpPort() const { return m_mcpPort; }

void LiquidGlassManager::setMcpPort(quint16 port)
{
    if (m_mcpPort == port) return;
    m_mcpPort = port;
    QSettings().setValue(QStringLiteral("mcp/port"), static_cast<int>(m_mcpPort));
    emit mcpConfigChanged();
}

bool LiquidGlassManager::mcpReadOnly() const { return m_mcpReadOnly; }

void LiquidGlassManager::setMcpReadOnly(bool readOnly)
{
    if (m_mcpReadOnly == readOnly) return;
    m_mcpReadOnly = readOnly;
    QSettings().setValue(QStringLiteral("mcp/readOnly"), m_mcpReadOnly);
    emit mcpConfigChanged();
}

bool LiquidGlassManager::isDarkEffective() const
{
    if (m_themeMode == ThemeMode::Dark) return true;
    if (m_themeMode == ThemeMode::Light) return false;
    if (!qApp || !qApp->styleHints()) return false;
    return qApp->styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

bool LiquidGlassManager::isDarkTheme()
{
    return instance().isDarkEffective();
}

void LiquidGlassManager::applyToWindow(QWidget* window, bool enabled) const
{
    if (!window) return;
    window->setAttribute(Qt::WA_TranslucentBackground, enabled);
    window->setAttribute(Qt::WA_NoSystemBackground, enabled);

    QWindow* handle = window->windowHandle();
    if (!handle) return;

#ifdef HAVE_KF6_WINDOWSYSTEM
    KWindowEffects::enableBlurBehind(handle, enabled);
    KWindowEffects::enableBackgroundContrast(handle, enabled, 1.15, 1.24, 1.32);
#endif

#ifdef PLATFORM_WINDOWS
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        const BOOL useDark = isDarkEffective() ? TRUE : FALSE;
        DwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark));
        const DWORD backdrop = enabled ? 2u : 1u;
        DwmSetWindowAttribute(hwnd, 38, &backdrop, sizeof(backdrop));
    }
#endif
}

void LiquidGlassManager::paintGlassBackdrop(QPainter& painter,
                                            const QRect& rect,
                                            bool dark,
                                            bool glassEnabled,
                                            int radius) const
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF rf(rect);
    QPainterPath clipPath;
    if (radius > 0) {
        clipPath.addRoundedRect(rf.adjusted(0.5, 0.5, -0.5, -0.5),
                                static_cast<qreal>(radius),
                                static_cast<qreal>(radius));
        painter.setClipPath(clipPath);
    }

    const QColor acc = accentColor(dark);

    if (!glassEnabled) {
        QLinearGradient solidGrad(rf.topLeft(), rf.bottomLeft());
        if (dark) {
            solidGrad.setColorAt(0.0, QColor(26, 29, 36));
            solidGrad.setColorAt(1.0, QColor(19, 21, 27));
        } else {
            solidGrad.setColorAt(0.0, QColor(246, 248, 252));
            solidGrad.setColorAt(1.0, QColor(235, 240, 248));
        }
        painter.fillRect(rf, solidGrad);

        QRadialGradient glow(QPointF(rf.width() * 0.14, rf.height() * 0.08),
                             qMax(rf.width(), rf.height()) * 0.58);
        glow.setColorAt(0.0, QColor(acc.red(), acc.green(), acc.blue(), dark ? 22 : 16));
        glow.setColorAt(1.0, Qt::transparent);
        painter.fillRect(rf, glow);

        if (radius > 0) {
            painter.setClipping(false);
            painter.setPen(QPen(dark ? QColor(255, 255, 255, 26) : QColor(15, 23, 42, 22), 1.0));
            painter.drawPath(clipPath);
        }
        painter.restore();
        return;
    }

    const int alphaTop = std::clamp((m_glassOpacity * 245) / 100, 125, 242);
    const int alphaBot = std::clamp(alphaTop + 18, 140, 250);

    QLinearGradient baseGrad(rf.topLeft(), rf.bottomLeft());
    if (dark) {
        baseGrad.setColorAt(0.0, QColor(22, 25, 33, alphaTop));
        baseGrad.setColorAt(1.0, QColor(15, 17, 23, alphaBot));
    } else {
        baseGrad.setColorAt(0.0, QColor(248, 250, 255, alphaTop));
        baseGrad.setColorAt(1.0, QColor(235, 240, 249, alphaBot));
    }
    painter.fillRect(rf, baseGrad);

    QRadialGradient ambient(QPointF(rf.width() * 0.15, rf.height() * 0.06),
                            qMax(rf.width(), rf.height()) * 0.65);
    ambient.setColorAt(0.0, QColor(acc.red(), acc.green(), acc.blue(), dark ? 34 : 24));
    ambient.setColorAt(0.55, QColor(acc.red(), acc.green(), acc.blue(), dark ? 8 : 6));
    ambient.setColorAt(1.0, Qt::transparent);
    painter.fillRect(rf, ambient);

    QLinearGradient sheen(rf.topLeft(), QPointF(rf.right(), rf.top() + rf.height() * 0.52));
    if (dark) {
        sheen.setColorAt(0.0, QColor(255, 255, 255, 18));
        sheen.setColorAt(0.45, QColor(255, 255, 255, 6));
        sheen.setColorAt(1.0, QColor(255, 255, 255, 0));
    } else {
        sheen.setColorAt(0.0, QColor(255, 255, 255, 110));
        sheen.setColorAt(0.45, QColor(255, 255, 255, 32));
        sheen.setColorAt(1.0, QColor(255, 255, 255, 0));
    }
    painter.fillRect(rf, sheen);

    if (radius > 0) {
        painter.setClipping(false);
        painter.setPen(QPen(dark ? QColor(255, 255, 255, 40) : QColor(255, 255, 255, 210), 1.0));
        painter.drawPath(clipPath);
    } else {
        painter.setPen(QPen(dark ? QColor(255, 255, 255, 40) : QColor(255, 255, 255, 215), 1.0));
        painter.drawLine(QPointF(rf.left(), rf.top() + 0.5),
                         QPointF(rf.right(), rf.top() + 0.5));
    }

    painter.restore();
}

QString LiquidGlassManager::buildStyleSheet(bool dark, bool glassEnabled) const
{
    const QColor accColor = accentColor(dark);
    const QString accent  = accColor.name();
    const QString accentSoft = QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(accColor.red()).arg(accColor.green()).arg(accColor.blue())
        .arg(dark ? QStringLiteral("0.20") : QStringLiteral("0.14"));
    const QString accentStrong = QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(accColor.red()).arg(accColor.green()).arg(accColor.blue())
        .arg(dark ? QStringLiteral("0.30") : QStringLiteral("0.22"));

    const QString textPrimary  = dark ? QStringLiteral("#f3f5f8") : QStringLiteral("#181b20");
    const QString textMuted    = dark ? QStringLiteral("#9ca5b4") : QStringLiteral("#5b6372");
    const QString mainBg       = glassEnabled ? QStringLiteral("transparent")
                                              : (dark ? QStringLiteral("#1b1d23") : QStringLiteral("#f1f4f9"));
    const QString barBg        = glassEnabled ? (dark ? QStringLiteral("rgba(255, 255, 255, 0.035)") : QStringLiteral("rgba(255, 255, 255, 0.34)"))
                                              : (dark ? QStringLiteral("rgba(255, 255, 255, 0.04)") : QStringLiteral("rgba(255, 255, 255, 0.55)"));
    const QString cardBg       = glassEnabled ? (dark ? QStringLiteral("rgba(24, 27, 35, 0.62)") : QStringLiteral("rgba(255, 255, 255, 0.74)"))
                                              : (dark ? QStringLiteral("#22252d") : QStringLiteral("#ffffff"));
    const QString settingsCard = glassEnabled ? (dark ? QStringLiteral("rgba(30, 34, 44, 0.58)") : QStringLiteral("rgba(255, 255, 255, 0.80)"))
                                              : (dark ? QStringLiteral("#252832") : QStringLiteral("#ffffff"));
    const QString borderCol    = dark ? QStringLiteral("rgba(255, 255, 255, 0.10)") : QStringLiteral("rgba(15, 23, 42, 0.09)");
    const QString hoverBg      = dark ? QStringLiteral("rgba(255, 255, 255, 0.08)") : QStringLiteral("rgba(15, 23, 42, 0.05)");
    const QString pressedBg    = dark ? QStringLiteral("rgba(255, 255, 255, 0.14)") : QStringLiteral("rgba(15, 23, 42, 0.09)");
    const QString pillBg       = glassEnabled ? (dark ? QStringLiteral("rgba(255, 255, 255, 0.065)") : QStringLiteral("rgba(255, 255, 255, 0.72)"))
                                              : (dark ? QStringLiteral("#2b2f3a") : QStringLiteral("#ffffff"));
    const QString menuBg       = dark ? QStringLiteral("rgba(28, 31, 39, 0.96)") : QStringLiteral("rgba(251, 252, 255, 0.97)");
    const QString scrollTrack  = dark ? QStringLiteral("#1d2029") : QStringLiteral("#eef2f8");
    const QString scrollHandle = dark ? QStringLiteral("#464d5e") : QStringLiteral("#b4becf");
    const QString scrollHover  = dark ? QStringLiteral("#646e85") : QStringLiteral("#8b97ad");
    const QString rowH         = QString::number(m_rowDensity);

    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background: %1;
            color: %2;
            font-size: 13px;
        }
        QWidget#SettingsScrollContent, QWidget#IsolatedSection {
            background: transparent;
        }
        QScrollArea#SettingsScroll {
            background: transparent;
            border: none;
        }
        QFrame#SettingsCard, QFrame#DolphinSectionCard {
            background: %16;
            border: 1px solid %5;
            border-radius: 12px;
        }
        QLabel#SettingsHeaderTitle {
            font-size: 20px;
            font-weight: 700;
            color: %2;
        }
        QLabel#SettingsCardTitle {
            font-size: 14px;
            font-weight: 700;
            color: %2;
        }
        QLabel#MutedLabel {
            color: %3;
            font-size: 12px;
        }
        QMenu {
            background: %9;
            color: %2;
            border: 1px solid %5;
            border-radius: 10px;
            padding: 5px;
        }
        QMenu::item {
            padding: 6px 24px 6px 12px;
            border-radius: 6px;
        }
        QMenu::item:selected {
            background: %12;
        }
        QMenu::separator {
            height: 1px;
            background: %5;
            margin: 4px 8px;
        }
        QToolBar {
            background: %13;
            border: none;
            border-bottom: 1px solid %5;
            padding: 5px 10px;
            spacing: 4px;
        }
        QToolBar::separator {
            width: 1px;
            background: %5;
            margin: 5px 5px;
        }
        QToolButton {
            background: transparent;
            color: %2;
            border: 1px solid transparent;
            border-radius: 7px;
            padding: 5px 9px;
        }
        QToolButton:hover {
            background: %6;
            border-color: %5;
        }
        QToolButton:pressed {
            background: %7;
        }
        QToolButton:checked {
            background: %12;
            border-color: %11;
        }
        QToolButton:disabled {
            color: %3;
        }
        QPushButton {
            background: %8;
            color: %2;
            border: 1px solid %5;
            border-radius: 8px;
            padding: 6px 14px;
            font-weight: 500;
        }
        QPushButton:hover {
            background: %6;
            border-color: %11;
        }
        QPushButton:pressed {
            background: %7;
        }
        QPushButton#PrimaryButton {
            background: %12;
            border: 1px solid %11;
            font-weight: 600;
        }
        QPushButton#PrimaryButton:hover {
            background: %14;
        }
        QComboBox {
            background: %8;
            color: %2;
            border: 1px solid %5;
            border-radius: 8px;
            padding: 5px 12px;
            min-width: 150px;
        }
        QComboBox:hover {
            border-color: %11;
        }
        QComboBox::drop-down {
            border: none;
            width: 22px;
        }
        QComboBox QAbstractItemView {
            background: %9;
            color: %2;
            border: 1px solid %5;
            border-radius: 8px;
            selection-background-color: %12;
            outline: 0;
        }
        QCheckBox {
            color: %2;
            spacing: 8px;
        }
        QCheckBox::indicator {
            width: 18px;
            height: 18px;
            border-radius: 5px;
            border: 1px solid %5;
            background: %8;
        }
        QCheckBox::indicator:checked {
            background: %11;
            border-color: %11;
        }
        QSlider::groove:horizontal {
            height: 5px;
            border-radius: 2px;
            background: %5;
        }
        QSlider::sub-page:horizontal {
            height: 5px;
            border-radius: 2px;
            background: %11;
        }
        QSlider::handle:horizontal {
            background: %11;
            border: 2px solid %2;
            width: 14px;
            height: 14px;
            margin: -5px 0;
            border-radius: 8px;
        }
        QSlider::sub-page:horizontal:disabled,
        QSlider::handle:horizontal:disabled {
            background: %3;
        }
        QDockWidget {
            background: transparent;
            color: %2;
        }
        QListWidget#SidebarList, QListWidget#SettingsNavList {
            background: transparent;
            border: none;
            outline: 0;
            padding: 6px;
        }
        QSplitter {
            background: transparent;
        }
        QSplitter::handle {
            background: %5;
            width: 1px;
            margin: 10px 4px;
        }
        QTabWidget#PaneTabs::pane {
            border: none;
            background: transparent;
        }
        QTabBar {
            background: transparent;
        }
        QTabBar::tab {
            background: transparent;
            color: %3;
            border: 1px solid transparent;
            border-radius: 8px;
            padding: 5px 12px;
            margin-right: 4px;
            margin-bottom: 4px;
        }
        QTabBar::tab:hover {
            background: %6;
            color: %2;
        }
        QTabBar::tab:selected {
            background: %8;
            color: %2;
            border-color: %5;
        }
        QTreeView, QListView#IconFileView {
            background: %4;
            color: %2;
            border: 1px solid %5;
            border-radius: 12px;
            outline: 0;
            padding: 5px;
            selection-background-color: transparent;
        }
        QTreeView::item {
            height: %17px;
            padding: 2px 6px;
            border: none;
            border-radius: 0px;
            background: transparent;
        }
        QTreeView::item:hover, QTreeView::item:selected {
            background: transparent;
        }
        QListView#IconFileView::item {
            border-radius: 9px;
            padding: 6px;
        }
        QListView#IconFileView::item:hover {
            background: %6;
        }
        QListView#IconFileView::item:selected {
            background: %14;
            color: %2;
        }
        QHeaderView {
            background: transparent;
        }
        QHeaderView::section {
            background: transparent;
            color: %3;
            border: none;
            border-bottom: 1px solid %5;
            padding: 7px 10px;
            font-size: 12px;
            font-weight: 600;
        }
        QHeaderView::section:hover {
            color: %2;
            background: %6;
        }
        AddressBar {
            background: %8;
            border: 1px solid %5;
            border-radius: 9px;
        }
        AddressBar QToolButton {
            background: transparent;
            border: none;
            border-radius: 6px;
            padding: 3px 7px;
            font-size: 12px;
            color: %2;
        }
        AddressBar QToolButton:hover {
            background: %6;
        }
        AddressBar QLabel {
            color: %3;
            font-size: 11px;
            padding: 0 1px;
        }
        QLineEdit, QKeySequenceEdit, QPlainTextEdit, QTextEdit {
            background: %8;
            color: %2;
            border: 1px solid %5;
            border-radius: 9px;
            padding: 4px 10px;
            selection-background-color: %11;
        }
        QLineEdit:focus, QKeySequenceEdit:focus, QPlainTextEdit:focus {
            border: 1px solid %11;
        }
        QStatusBar {
            background: %13;
            color: %3;
            border-top: 1px solid %5;
            font-size: 11px;
            padding: 3px 12px;
        }
        QStatusBar::item {
            border: none;
        }
        QAbstractScrollArea::corner {
            background: transparent;
            border: none;
        }
        QScrollBar:vertical {
            background: %18;
            border: none;
            border-radius: 4px;
            width: 8px;
            margin: 0px;
        }
        QScrollBar::handle:vertical {
            background: %10;
            border: none;
            border-radius: 4px;
            min-height: 32px;
        }
        QScrollBar::handle:vertical:hover {
            background: %15;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
            background: none;
            border: none;
            height: 0px;
        }
        QScrollBar:horizontal {
            background: %18;
            border: none;
            border-radius: 4px;
            height: 8px;
            margin: 0px;
        }
        QScrollBar::handle:horizontal {
            background: %10;
            border: none;
            border-radius: 5px;
            min-width: 32px;
        }
        QScrollBar::handle:horizontal:hover {
            background: %15;
        }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
        QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
            background: none;
            border: none;
            width: 0px;
        }
    )").arg(
        mainBg,       // %1
        textPrimary,  // %2
        textMuted,    // %3
        cardBg,       // %4
        borderCol,    // %5
        hoverBg,      // %6
        pressedBg,    // %7
        pillBg,       // %8
        menuBg,       // %9
        scrollHandle, // %10
        accent,       // %11
        accentSoft,   // %12
        barBg,        // %13
        accentStrong, // %14
        scrollHover,  // %15
        settingsCard, // %16
        rowH,         // %17
        scrollTrack   // %18
    );
}

// ─────────────────────────────────────────────────────────────────────────────
// ShortcutManager
// ─────────────────────────────────────────────────────────────────────────────

ShortcutManager& ShortcutManager::instance()
{
    static ShortcutManager inst;
    return inst;
}

ShortcutManager::ShortcutManager(QObject* parent)
    : QObject(parent)
{
}

const QVector<ShortcutEntry>& ShortcutManager::entries()
{
    static const QVector<ShortcutEntry> list = {
        {QStringLiteral("split"),      QStringLiteral("sc.split"),      QStringLiteral("F3")},
        {QStringLiteral("new_tab"),    QStringLiteral("sc.new_tab"),    QStringLiteral("Ctrl+T")},
        {QStringLiteral("close_tab"),  QStringLiteral("sc.close_tab"),  QStringLiteral("Ctrl+W")},
        {QStringLiteral("detach"),     QStringLiteral("sc.detach"),     QStringLiteral("Ctrl+Shift+D")},
        {QStringLiteral("location"),   QStringLiteral("sc.location"),   QStringLiteral("Ctrl+L")},
        {QStringLiteral("search"),     QStringLiteral("sc.search"),     QStringLiteral("Ctrl+F")},
        {QStringLiteral("hidden"),     QStringLiteral("sc.hidden"),     QStringLiteral("Ctrl+H")},
        {QStringLiteral("new_folder"), QStringLiteral("sc.new_folder"), QStringLiteral("Ctrl+Shift+N")},
        {QStringLiteral("rename"),     QStringLiteral("sc.rename"),     QStringLiteral("F2")},
        {QStringLiteral("refresh"),    QStringLiteral("sc.refresh"),    QStringLiteral("F5")},
        {QStringLiteral("quicklook"),  QStringLiteral("sc.quicklook"),  QStringLiteral("Space")},
        {QStringLiteral("settings"),   QStringLiteral("sc.settings"),   QStringLiteral("Ctrl+,")},
        {QStringLiteral("back"),       QStringLiteral("sc.back"),       QStringLiteral("Alt+Left")},
        {QStringLiteral("forward"),    QStringLiteral("sc.forward"),    QStringLiteral("Alt+Right")},
        {QStringLiteral("up"),         QStringLiteral("sc.up"),         QStringLiteral("Alt+Up")},
    };
    return list;
}

void ShortcutManager::init()
{
    QSettings s;
    m_map.clear();
    for (const auto& e : entries()) {
        const QString saved = s.value(QStringLiteral("shortcuts/") + e.id, e.defaultSeq).toString();
        m_map.insert(e.id, QKeySequence(saved));
    }
}

QKeySequence ShortcutManager::sequence(const QString& actionId) const
{
    return m_map.value(actionId);
}

void ShortcutManager::setSequence(const QString& actionId, const QKeySequence& seq)
{
    if (m_map.value(actionId) == seq) {
        return;
    }
    m_map.insert(actionId, seq);
    QSettings().setValue(QStringLiteral("shortcuts/") + actionId, seq.toString());
    emit shortcutsChanged();
}

void ShortcutManager::resetDefaults()
{
    QSettings s;
    for (const auto& e : entries()) {
        s.remove(QStringLiteral("shortcuts/") + e.id);
        m_map.insert(e.id, QKeySequence(e.defaultSeq));
    }
    emit shortcutsChanged();
}

// ─────────────────────────────────────────────────────────────────────────────
// CloudServiceRegistry
// ─────────────────────────────────────────────────────────────────────────────

CloudServiceRegistry& CloudServiceRegistry::instance()
{
    static CloudServiceRegistry inst;
    return inst;
}

CloudServiceRegistry::CloudServiceRegistry(QObject* parent)
    : QObject(parent)
{
}

QStringList CloudServiceRegistry::supportedProviders()
{
    return {
        QStringLiteral("webdav"),
        QStringLiteral("drive"),
        QStringLiteral("onedrive"),
        QStringLiteral("protondrive"),
        QStringLiteral("mega"),
        QStringLiteral("dropbox"),
        QStringLiteral("pcloud"),
        QStringLiteral("s3"),
    };
}

QString CloudServiceRegistry::providerDisplayName(const QString& providerId)
{
    if (providerId == QLatin1String("webdav"))      return QStringLiteral("WebDAV / Nextcloud");
    if (providerId == QLatin1String("drive"))       return QStringLiteral("Google Drive");
    if (providerId == QLatin1String("onedrive"))    return QStringLiteral("Microsoft OneDrive");
    if (providerId == QLatin1String("protondrive")) return QStringLiteral("Proton Drive");
    if (providerId == QLatin1String("mega"))        return QStringLiteral("MEGA");
    if (providerId == QLatin1String("dropbox"))     return QStringLiteral("Dropbox");
    if (providerId == QLatin1String("pcloud"))      return QStringLiteral("pCloud");
    if (providerId == QLatin1String("s3"))          return QStringLiteral("S3 / MinIO");
    return providerId;
}

void CloudServiceRegistry::init()
{
    m_services.clear();
    const QByteArray raw = QSettings().value(QStringLiteral("cloud/servicesJson")).toByteArray();
    if (!raw.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        for (const QJsonValue& v : doc.array()) {
            const QJsonObject o = v.toObject();
            CloudServiceEntry e;
            e.id = o.value(QStringLiteral("id")).toString();
            e.provider = o.value(QStringLiteral("provider")).toString();
            e.label = o.value(QStringLiteral("label")).toString();
            e.mountPath = o.value(QStringLiteral("mountPath")).toString();
            e.endpoint = o.value(QStringLiteral("endpoint")).toString();
            e.token = QString::fromUtf8(QByteArray::fromBase64(
                o.value(QStringLiteral("tokenB64")).toString().toLatin1()));
            if (!e.id.isEmpty() && !e.mountPath.isEmpty()) {
                m_services.append(e);
            }
        }
    }
    if (m_services.isEmpty()) {
        const QString defaultMount =
            QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + QStringLiteral("/Cloud");
        m_services.append({QStringLiteral("default-cloud"), QStringLiteral("webdav"),
                           QStringLiteral("Cloud Locale"), defaultMount, QString(), QString()});
    }
}

const QVector<CloudServiceEntry>& CloudServiceRegistry::services() const
{
    return m_services;
}

void CloudServiceRegistry::addService(const CloudServiceEntry& entry)
{
    CloudServiceEntry copy = entry;
    if (copy.id.isEmpty()) {
        copy.id = QUuid::createUuid().toString(QUuid::Id128).left(8);
    }
    if (!copy.mountPath.isEmpty()) {
        QDir().mkpath(copy.mountPath);
    }
    m_services.append(copy);
    save();
    emit servicesChanged();
}

void CloudServiceRegistry::removeService(const QString& id)
{
    for (int i = 0; i < m_services.size(); ++i) {
        if (m_services.at(i).id == id) {
            m_services.removeAt(i);
            save();
            emit servicesChanged();
            return;
        }
    }
}

void CloudServiceRegistry::save() const
{
    QJsonArray arr;
    for (const auto& e : m_services) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), e.id);
        o.insert(QStringLiteral("provider"), e.provider);
        o.insert(QStringLiteral("label"), e.label);
        o.insert(QStringLiteral("mountPath"), e.mountPath);
        if (!e.endpoint.isEmpty()) {
            o.insert(QStringLiteral("endpoint"), e.endpoint);
        }
        if (!e.token.isEmpty()) {
            o.insert(QStringLiteral("tokenB64"), QString::fromLatin1(e.token.toUtf8().toBase64()));
        }
        arr.append(o);
    }
    QSettings().setValue(QStringLiteral("cloud/servicesJson"),
                         QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

// ─────────────────────────────────────────────────────────────────────────────
// fluentIcon — uniform 1.4px-stroke monochrome Fluent vector icons
// ─────────────────────────────────────────────────────────────────────────────
QIcon fluentIcon(const QString& name, const QColor& color, int size)
{
    QPixmap pix(size * 2, size * 2);
    pix.setDevicePixelRatio(2.0);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    const qreal s = static_cast<qreal>(size) / 18.0;
    p.scale(s, s);

    if (name == QLatin1String("back")) {
        p.drawLine(QPointF(14.0, 9.0), QPointF(4.0, 9.0));
        p.drawPolyline(QPolygonF({QPointF(8.2, 4.8), QPointF(4.0, 9.0), QPointF(8.2, 13.2)}));
    } else if (name == QLatin1String("forward")) {
        p.drawLine(QPointF(4.0, 9.0), QPointF(14.0, 9.0));
        p.drawPolyline(QPolygonF({QPointF(9.8, 4.8), QPointF(14.0, 9.0), QPointF(9.8, 13.2)}));
    } else if (name == QLatin1String("up")) {
        p.drawLine(QPointF(9.0, 14.0), QPointF(9.0, 4.0));
        p.drawPolyline(QPolygonF({QPointF(4.8, 8.2), QPointF(9.0, 4.0), QPointF(13.2, 8.2)}));
    } else if (name == QLatin1String("refresh")) {
        // Uniform thin-stroke circular arrow matching back/forward/up
        p.drawArc(QRectF(4.0, 4.0, 10.0, 10.0), 40 * 16, 285 * 16);
        p.drawPolyline(QPolygonF({QPointF(11.3, 3.6), QPointF(14.1, 4.8), QPointF(12.9, 7.6)}));
    } else if (name == QLatin1String("new_folder")) {
        p.drawRoundedRect(QRectF(2.5, 4.0, 13.0, 10.5), 2.0, 2.0);
        p.drawLine(QPointF(2.5, 7.0), QPointF(15.5, 7.0));
        p.drawLine(QPointF(9.0, 9.0), QPointF(9.0, 12.6));
        p.drawLine(QPointF(7.2, 10.8), QPointF(10.8, 10.8));
    } else if (name == QLatin1String("cut")) {
        p.drawEllipse(QPointF(5.5, 13.0), 2.0, 2.0);
        p.drawEllipse(QPointF(12.5, 13.0), 2.0, 2.0);
        p.drawLine(QPointF(6.8, 11.4), QPointF(12.8, 3.5));
        p.drawLine(QPointF(11.2, 11.4), QPointF(5.2, 3.5));
    } else if (name == QLatin1String("copy")) {
        p.drawRoundedRect(QRectF(6.0, 5.5, 8.5, 10.0), 1.6, 1.6);
        p.drawPolyline(QPolygonF({QPointF(6.0, 12.5), QPointF(3.8, 12.5), QPointF(3.8, 3.2), QPointF(11.5, 3.2), QPointF(11.5, 5.5)}));
    } else if (name == QLatin1String("paste")) {
        p.drawRoundedRect(QRectF(4.0, 4.2, 10.0, 11.3), 1.6, 1.6);
        p.drawRoundedRect(QRectF(6.5, 2.5, 5.0, 2.6), 1.0, 1.0);
        p.drawLine(QPointF(6.5, 9.0), QPointF(11.5, 9.0));
        p.drawLine(QPointF(6.5, 12.0), QPointF(10.0, 12.0));
    } else if (name == QLatin1String("rename")) {
        p.drawPolyline(QPolygonF({QPointF(3.5, 14.5), QPointF(4.3, 11.3), QPointF(12.2, 3.4), QPointF(14.6, 5.8), QPointF(6.7, 13.7), QPointF(3.5, 14.5)}));
    } else if (name == QLatin1String("delete")) {
        p.drawLine(QPointF(3.5, 5.2), QPointF(14.5, 5.2));
        p.drawLine(QPointF(7.0, 3.2), QPointF(11.0, 3.2));
        p.drawRoundedRect(QRectF(4.8, 5.2, 8.4, 10.0), 1.4, 1.4);
        p.drawLine(QPointF(7.5, 8.0), QPointF(7.5, 12.5));
        p.drawLine(QPointF(10.5, 8.0), QPointF(10.5, 12.5));
    } else if (name == QLatin1String("details")) {
        p.drawLine(QPointF(3.5, 5.0), QPointF(14.5, 5.0));
        p.drawLine(QPointF(3.5, 9.0), QPointF(14.5, 9.0));
        p.drawLine(QPointF(3.5, 13.0), QPointF(14.5, 13.0));
    } else if (name == QLatin1String("icons")) {
        p.drawRoundedRect(QRectF(3.2, 3.2, 4.8, 4.8), 1.1, 1.1);
        p.drawRoundedRect(QRectF(10.0, 3.2, 4.8, 4.8), 1.1, 1.1);
        p.drawRoundedRect(QRectF(3.2, 10.0, 4.8, 4.8), 1.1, 1.1);
        p.drawRoundedRect(QRectF(10.0, 10.0, 4.8, 4.8), 1.1, 1.1);
    } else if (name == QLatin1String("split")) {
        p.drawRoundedRect(QRectF(2.8, 3.5, 12.4, 11.0), 1.8, 1.8);
        p.drawLine(QPointF(9.0, 3.5), QPointF(9.0, 14.5));
    } else if (name == QLatin1String("detach")) {
        p.drawRoundedRect(QRectF(3.0, 5.2, 9.4, 9.4), 1.6, 1.6);
        p.drawLine(QPointF(9.0, 9.0), QPointF(14.8, 3.2));
        p.drawPolyline(QPolygonF({QPointF(10.8, 3.2), QPointF(14.8, 3.2), QPointF(14.8, 7.2)}));
    } else if (name == QLatin1String("plus")) {
        p.drawLine(QPointF(9.0, 4.0), QPointF(9.0, 14.0));
        p.drawLine(QPointF(4.0, 9.0), QPointF(14.0, 9.0));
    } else if (name == QLatin1String("settings")) {
        p.drawEllipse(QPointF(9.0, 9.0), 2.5, 2.5);
        p.drawEllipse(QPointF(9.0, 9.0), 5.6, 5.6);
    } else if (name == QLatin1String("palette")) {
        p.drawEllipse(QPointF(9.0, 9.0), 5.8, 5.8);
        p.drawPoint(QPointF(7.0, 7.0));
        p.drawPoint(QPointF(11.0, 7.2));
        p.drawPoint(QPointF(7.2, 11.0));
    } else if (name == QLatin1String("keyboard")) {
        p.drawRoundedRect(QRectF(2.5, 4.8, 13.0, 8.4), 1.6, 1.6);
        p.drawLine(QPointF(5.5, 10.6), QPointF(12.5, 10.6));
        p.drawPoint(QPointF(5.5, 7.6));
        p.drawPoint(QPointF(9.0, 7.6));
        p.drawPoint(QPointF(12.5, 7.6));
    } else if (name == QLatin1String("server")) {
        p.drawRoundedRect(QRectF(3.0, 3.6, 12.0, 4.4), 1.4, 1.4);
        p.drawRoundedRect(QRectF(3.0, 10.0, 12.0, 4.4), 1.4, 1.4);
        p.drawPoint(QPointF(5.6, 5.8));
        p.drawPoint(QPointF(5.6, 12.2));
    } else if (name == QLatin1String("globe")) {
        p.drawEllipse(QPointF(9.0, 9.0), 5.8, 5.8);
        p.drawEllipse(QPointF(9.0, 9.0), 2.6, 5.8);
        p.drawLine(QPointF(3.4, 9.0), QPointF(14.6, 9.0));
    } else if (name == QLatin1String("info")) {
        p.drawEllipse(QPointF(9.0, 9.0), 5.8, 5.8);
        p.drawLine(QPointF(9.0, 8.4), QPointF(9.0, 12.4));
        p.drawPoint(QPointF(9.0, 6.0));
    } else if (name == QLatin1String("volume")) {
        p.drawPolyline(QPolygonF({QPointF(3.5, 7.2), QPointF(6.2, 7.2), QPointF(9.5, 4.4), QPointF(9.5, 13.6), QPointF(6.2, 10.8), QPointF(3.5, 10.8), QPointF(3.5, 7.2)}));
        p.drawArc(QRectF(10.0, 6.0, 4.5, 6.0), -55 * 16, 110 * 16);
    } else if (name == QLatin1String("save")) {
        p.drawRoundedRect(QRectF(3.2, 3.2, 11.6, 11.6), 1.6, 1.6);
        p.drawRoundedRect(QRectF(5.8, 3.2, 6.4, 4.0), 0.8, 0.8);
        p.drawRoundedRect(QRectF(5.4, 9.8, 7.2, 5.0), 0.8, 0.8);
    } else if (name == QLatin1String("home")) {
        p.drawPolyline(QPolygonF({QPointF(3.0, 8.8), QPointF(9.0, 3.4), QPointF(15.0, 8.8)}));
        p.drawPolyline(QPolygonF({QPointF(4.8, 7.6), QPointF(4.8, 14.6), QPointF(13.2, 14.6), QPointF(13.2, 7.6)}));
    } else if (name == QLatin1String("desktop")) {
        p.drawRoundedRect(QRectF(2.8, 3.5, 12.4, 8.6), 1.5, 1.5);
        p.drawLine(QPointF(9.0, 12.1), QPointF(9.0, 14.6));
        p.drawLine(QPointF(6.0, 14.6), QPointF(12.0, 14.6));
    } else if (name == QLatin1String("downloads")) {
        p.drawLine(QPointF(9.0, 3.2), QPointF(9.0, 11.5));
        p.drawPolyline(QPolygonF({QPointF(5.5, 8.3), QPointF(9.0, 11.8), QPointF(12.5, 8.3)}));
        p.drawLine(QPointF(3.5, 14.5), QPointF(14.5, 14.5));
    } else if (name == QLatin1String("documents")) {
        p.drawRoundedRect(QRectF(4.2, 2.8, 9.6, 12.4), 1.5, 1.5);
        p.drawLine(QPointF(6.5, 6.5), QPointF(11.5, 6.5));
        p.drawLine(QPointF(6.5, 9.5), QPointF(11.5, 9.5));
        p.drawLine(QPointF(6.5, 12.5), QPointF(9.8, 12.5));
    } else if (name == QLatin1String("pictures")) {
        p.drawRoundedRect(QRectF(3.0, 3.8, 12.0, 10.4), 1.6, 1.6);
        p.drawEllipse(QPointF(6.4, 7.0), 1.1, 1.1);
        p.drawPolyline(QPolygonF({QPointF(4.2, 13.0), QPointF(8.0, 9.2), QPointF(10.8, 11.8), QPointF(12.6, 10.0), QPointF(14.5, 13.0)}));
    } else if (name == QLatin1String("music")) {
        p.drawEllipse(QPointF(5.5, 13.2), 1.9, 1.6);
        p.drawEllipse(QPointF(12.2, 12.2), 1.9, 1.6);
        p.drawPolyline(QPolygonF({QPointF(7.4, 13.0), QPointF(7.4, 4.2), QPointF(14.1, 3.2), QPointF(14.1, 12.0)}));
    } else if (name == QLatin1String("videos")) {
        p.drawRoundedRect(QRectF(2.8, 4.0, 12.4, 10.0), 1.6, 1.6);
        p.drawPolyline(QPolygonF({QPointF(7.5, 6.8), QPointF(11.6, 9.0), QPointF(7.5, 11.2), QPointF(7.5, 6.8)}));
    } else if (name == QLatin1String("disk")) {
        p.drawRoundedRect(QRectF(3.2, 4.8, 11.6, 8.4), 1.8, 1.8);
        p.drawLine(QPointF(3.2, 10.2), QPointF(14.8, 10.2));
        p.drawPoint(QPointF(12.2, 11.8));
    } else if (name == QLatin1String("cloud")) {
        p.drawRoundedRect(QRectF(3.0, 7.2, 12.0, 6.4), 3.2, 3.2);
        p.drawArc(QRectF(5.2, 4.4, 6.8, 6.4), 0, 180 * 16);
    } else if (name == QLatin1String("folder")) {
        p.drawRoundedRect(QRectF(2.6, 4.6, 12.8, 9.6), 1.8, 1.8);
        p.drawLine(QPointF(2.6, 7.4), QPointF(15.4, 7.4));
    } else if (name == QLatin1String("search")) {
        p.drawEllipse(QPointF(8.0, 8.0), 4.4, 4.4);
        p.drawLine(QPointF(11.3, 11.3), QPointF(15.0, 15.0));
    } else if (name == QLatin1String("check")) {
        p.drawPolyline(QPolygonF({QPointF(4.0, 9.4), QPointF(7.4, 12.8), QPointF(14.2, 5.4)}));
    }

    p.end();
    return QIcon(pix);
}

// ─────────────────────────────────────────────────────────────────────────────
// FluentToggleSwitch — animated Windows 11 pill toggle switch
// ─────────────────────────────────────────────────────────────────────────────

FluentToggleSwitch::FluentToggleSwitch(QWidget* parent)
    : QAbstractButton(parent)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(44, 24);
    connect(this, &QAbstractButton::toggled, this, [this](bool on) {
        const int dur = LiquidGlassManager::instance().effectiveAnimDuration(130);
        if (dur <= 0) {
            setKnobPos(on ? 1.0 : 0.0);
            return;
        }
        auto* anim = new QPropertyAnimation(this, "knobPos", this);
        anim->setDuration(dur);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        anim->setStartValue(m_knobPos);
        anim->setEndValue(on ? 1.0 : 0.0);
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

QSize FluentToggleSwitch::sizeHint() const
{
    return QSize(44, 24);
}

void FluentToggleSwitch::setKnobPos(qreal p)
{
    m_knobPos = p;
    update();
}

void FluentToggleSwitch::nextCheckState()
{
    QAbstractButton::nextCheckState();
    m_knobPos = isChecked() ? 1.0 : 0.0;
}

void FluentToggleSwitch::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const auto& lg = LiquidGlassManager::instance();
    const bool dark = lg.isDarkEffective();
    const QColor acc = lg.accentColor(dark);
    const bool checked = isChecked();
    const qreal t = checked ? qMax(m_knobPos, 0.0) : qMin(m_knobPos, 1.0);
    // Keep visual synced even when setChecked() is called before first paint
    const qreal pos = (checked && m_knobPos == 0.0) ? 1.0 : ((!checked && m_knobPos == 1.0) ? 0.0 : t);

    const QRectF track = QRectF(rect()).adjusted(1.5, 2.0, -1.5, -2.0);
    if (checked) {
        p.setPen(Qt::NoPen);
        p.setBrush(acc);
        p.drawRoundedRect(track, track.height() * 0.5, track.height() * 0.5);
    } else {
        p.setPen(QPen(dark ? QColor(255, 255, 255, 72) : QColor(15, 23, 42, 72), 1.3));
        p.setBrush(dark ? QColor(255, 255, 255, 18) : QColor(15, 23, 42, 16));
        p.drawRoundedRect(track, track.height() * 0.5, track.height() * 0.5);
    }

    const qreal knobR = 7.0;
    const qreal minX = track.left() + 3.0 + knobR;
    const qreal maxX = track.right() - 3.0 - knobR;
    const qreal cx = minX + ((maxX - minX) * pos);
    const qreal cy = track.center().y();

    p.setPen(Qt::NoPen);
    p.setBrush(checked ? (dark ? QColor(15, 23, 42) : QColor(255, 255, 255))
                       : (dark ? QColor(225, 230, 238) : QColor(65, 74, 90)));
    p.drawEllipse(QPointF(cx, cy), knobR, knobR);
}

// ─────────────────────────────────────────────────────────────────────────────
// Bidirectional Drag & Drop Helper + FluentTreeView / FluentListView
// ─────────────────────────────────────────────────────────────────────────────

QMimeData* buildLocalFileMimeData(const QAbstractItemView* view)
{
    if (!view || !view->selectionModel()) {
        return nullptr;
    }
    const QModelIndexList rows = view->selectionModel()->selectedRows(0);
    const QModelIndexList idxs = rows.isEmpty() ? view->selectionModel()->selectedIndexes() : rows;
    if (idxs.isEmpty()) {
        return nullptr;
    }

    const auto* proxy = qobject_cast<const QSortFilterProxyModel*>(view->model());
    const auto* fsModel = proxy
        ? qobject_cast<const QFileSystemModel*>(proxy->sourceModel())
        : qobject_cast<const QFileSystemModel*>(view->model());
    if (!fsModel) {
        return nullptr;
    }

    QList<QUrl> urls;
    QStringList plainPaths;
    for (const QModelIndex& idx : idxs) {
        if (idx.column() != 0) continue;
        const QModelIndex src = proxy ? proxy->mapToSource(idx) : idx;
        const QString path = fsModel->filePath(src);
        if (!path.isEmpty()) {
            const QUrl u = QUrl::fromLocalFile(path);
            if (!urls.contains(u)) {
                urls.append(u);
                plainPaths.append(path);
            }
        }
    }
    if (urls.isEmpty()) {
        return nullptr;
    }

    auto* mime = new QMimeData();
    mime->setUrls(urls);
    mime->setText(plainPaths.join(QLatin1Char('\n')));
    return mime;
}

static void executeBidirectionalDrag(QAbstractItemView* view, Qt::DropActions supportedActions)
{
    QMimeData* mime = buildLocalFileMimeData(view);
    if (!mime) {
        return;
    }
    const QList<QUrl> urls = mime->urls();
    const QString badgeText = (urls.size() == 1)
        ? QFileInfo(urls.first().toLocalFile()).fileName()
        : QStringLiteral("%1 elementi").arg(urls.size());

    const auto& lg = LiquidGlassManager::instance();
    const bool dark = lg.isDarkEffective();
    const QColor acc = lg.accentColor(dark);

    QFont f = view->font();
    f.setWeight(QFont::DemiBold);
    const QFontMetrics fm(f);
    const int w = qMin(260, fm.horizontalAdvance(badgeText) + 28);
    const int h = 30;

    QPixmap pix(w * 2, h * 2);
    pix.setDevicePixelRatio(2.0);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(acc, 1.2));
    p.setBrush(dark ? QColor(24, 28, 38, 230) : QColor(250, 252, 255, 238));
    p.drawRoundedRect(QRectF(1.0, 1.0, static_cast<qreal>(w - 2), static_cast<qreal>(h - 2)), 8.0, 8.0);
    p.setFont(f);
    p.setPen(dark ? QColor(243, 245, 248) : QColor(24, 27, 32));
    p.drawText(QRect(10, 0, w - 20, h), Qt::AlignCenter, fm.elidedText(badgeText, Qt::ElideMiddle, w - 20));
    p.end();

    auto* drag = new QDrag(view);
    drag->setMimeData(mime);
    drag->setPixmap(pix);
    drag->setHotSpot(QPoint(16, 15));
    drag->exec(supportedActions | Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
}

// ─────────────────────────────────────────────────────────────────────────────
// FluentTreeView — seamless full-row pill (eliminates segmented columns)
// ─────────────────────────────────────────────────────────────────────────────

FluentTreeView::FluentTreeView(QWidget* parent)
    : QTreeView(parent)
{
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
}

void FluentTreeView::startDrag(Qt::DropActions supportedActions)
{
    executeBidirectionalDrag(this, supportedActions);
}

// ─────────────────────────────────────────────────────────────────────────────
// FluentListView — Icon view with bidirectional Drag & Drop
// ─────────────────────────────────────────────────────────────────────────────

FluentListView::FluentListView(QWidget* parent)
    : QListView(parent)
{
}

void FluentListView::startDrag(Qt::DropActions supportedActions)
{
    executeBidirectionalDrag(this, supportedActions);
}

void FluentTreeView::mouseMoveEvent(QMouseEvent* event)
{
    const QModelIndex idx = indexAt(event->pos());
    if (idx.row() != m_hoveredIndex.row() || idx.parent() != m_hoveredIndex.parent()) {
        m_hoveredIndex = idx;
        viewport()->update();
    }
    QTreeView::mouseMoveEvent(event);
}

void FluentTreeView::leaveEvent(QEvent* event)
{
    if (m_hoveredIndex.isValid()) {
        m_hoveredIndex = QModelIndex();
        viewport()->update();
    }
    QTreeView::leaveEvent(event);
}

void FluentTreeView::drawRow(QPainter* painter,
                             const QStyleOptionViewItem& options,
                             const QModelIndex& index) const
{
    const bool selected = selectionModel() && selectionModel()->isRowSelected(index.row(), index.parent());
    const bool hovered = m_hoveredIndex.isValid()
                         && m_hoveredIndex.row() == index.row()
                         && m_hoveredIndex.parent() == index.parent();

    if (selected || hovered) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        const auto& lg = LiquidGlassManager::instance();
        const bool dark = lg.isDarkEffective();
        const QColor acc = lg.accentColor(dark);

        QColor bg;
        if (selected) {
            bg = QColor(acc.red(), acc.green(), acc.blue(), dark ? 52 : 36);
        } else {
            bg = dark ? QColor(255, 255, 255, 16) : QColor(15, 23, 42, 13);
        }

        const QRectF pillRect = QRectF(options.rect).adjusted(2.0, 1.5, -4.0, -1.5);
        painter->setPen(Qt::NoPen);
        painter->setBrush(bg);
        painter->drawRoundedRect(pillRect, 8.0, 8.0);
        painter->restore();
    }

    QStyleOptionViewItem cleanOpt(options);
    cleanOpt.state &= ~QStyle::State_MouseOver;
    QTreeView::drawRow(painter, cleanOpt, index);
}

// ─────────────────────────────────────────────────────────────────────────────
// FluentSidebarDelegate — Windows 11 Navigation Pane icon + pill + accent bar
// ─────────────────────────────────────────────────────────────────────────────

FluentSidebarDelegate::FluentSidebarDelegate(QObject* parent)
    : QStyledItemDelegate(parent)
{
}

QSize FluentSidebarDelegate::sizeHint(const QStyleOptionViewItem& option,
                                      const QModelIndex& index) const
{
    QSize s = QStyledItemDelegate::sizeHint(option, index);
    const bool isHeader = !(index.flags() & Qt::ItemIsSelectable);
    s.setHeight(isHeader ? 26 : 36);
    return s;
}

void FluentSidebarDelegate::paint(QPainter* painter,
                                  const QStyleOptionViewItem& option,
                                  const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const auto& lg = LiquidGlassManager::instance();
    const bool dark = lg.isDarkEffective();
    const QColor acc = lg.accentColor(dark);
    const bool isHeader = !(index.flags() & Qt::ItemIsSelectable);
    const QRect r = option.rect.adjusted(4, 2, -4, -2);
    const QString text = index.data(Qt::DisplayRole).toString();

    if (isHeader) {
        QFont f = option.font;
        f.setBold(true);
        f.setPointSizeF(f.pointSizeF() * 0.82);
        painter->setFont(f);
        painter->setPen(dark ? QColor(156, 165, 180) : QColor(91, 99, 114));
        const QRect textRect = r.adjusted(10, 5, -8, 0);
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeading, text);
        painter->restore();
        return;
    }

    const bool selected = (option.state & QStyle::State_Selected) != 0;
    const bool hovered  = (option.state & QStyle::State_MouseOver) != 0;

    if (selected || hovered) {
        QColor bg;
        if (selected) {
            bg = QColor(acc.red(), acc.green(), acc.blue(), dark ? 34 : 26);
        } else {
            bg = dark ? QColor(255, 255, 255, 16) : QColor(15, 23, 42, 13);
        }
        painter->setPen(Qt::NoPen);
        painter->setBrush(bg);
        painter->drawRoundedRect(QRectF(r), 8.0, 8.0);
    }

    const bool rtl = (option.direction == Qt::RightToLeft);

    if (selected) {
        const qreal barW = 3.0;
        const qreal barH = 16.0;
        const qreal barX = rtl ? (static_cast<qreal>(r.right()) - barW - 2.0)
                               : (static_cast<qreal>(r.left()) + 2.0);
        const qreal barY = static_cast<qreal>(r.center().y()) - (barH * 0.5);
        painter->setPen(Qt::NoPen);
        painter->setBrush(acc);
        painter->drawRoundedRect(QRectF(barX, barY, barW, barH), 1.5, 1.5);
    }

    const QString iconName = index.data(Qt::UserRole + 2).toString();
    const int iconSz = 16;
    const QColor iconCol = selected ? acc : (dark ? QColor(216, 222, 232) : QColor(52, 60, 74));
    if (!iconName.isEmpty()) {
        const int iconX = rtl ? (r.right() - 12 - iconSz) : (r.left() + 12);
        const int iconY = r.center().y() - (iconSz / 2);
        fluentIcon(iconName, iconCol, iconSz).paint(painter, QRect(iconX, iconY, iconSz, iconSz));
    }

    QFont f = option.font;
    if (selected) {
        f.setWeight(QFont::DemiBold);
    }
    painter->setFont(f);
    painter->setPen(dark ? QColor(243, 245, 248) : QColor(24, 27, 32));

    const int padLead = iconName.isEmpty() ? 14 : 36;
    const QRect textRect = rtl ? r.adjusted(10, 0, -padLead, 0)
                               : r.adjusted(padLead, 0, -10, 0);
    const QString elided = painter->fontMetrics().elidedText(text, Qt::ElideRight, textRect.width());
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeading, elided);

    // Subtle green online dot for awake Cloud services (Qt::UserRole + 3 == true)
    if (index.data(Qt::UserRole + 3).toBool()) {
        const qreal dotX = rtl ? static_cast<qreal>(r.left() + 10)
                               : static_cast<qreal>(r.right() - 12);
        const qreal dotY = static_cast<qreal>(r.center().y()) - 3.5;
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(74, 222, 128));
        painter->drawEllipse(QRectF(dotX, dotY, 7.0, 7.0));
    }

    painter->restore();
}

} // namespace PandaManager
