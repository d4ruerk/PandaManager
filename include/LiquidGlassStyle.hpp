// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QIcon>
#include <QKeySequence>
#include <QListView>
#include <QMap>
#include <QObject>
#include <QPainter>
#include <QPersistentModelIndex>
#include <QRect>
#include <QString>
#include <QStyledItemDelegate>
#include <QTreeView>
#include <QVector>

class QWidget;

namespace PandaManager {

struct AccentPreset {
    QString id;
    QColor  darkColor;
    QColor  lightColor;
};

struct CloudServiceEntry {
    QString id;
    QString provider; // "drive", "onedrive", "protondrive", "mega", "dropbox", "pcloud", "webdav", "s3"
    QString label;
    QString mountPath;
    QString endpoint; // optional native HTTPS / WebDAV / REST endpoint
    QString token;    // optional Bearer / API token (stored obfuscated)
};

struct ShortcutEntry {
    QString id;
    QString trKeyName;
    QString defaultSeq;
};

class LiquidGlassManager : public QObject {
    Q_OBJECT
public:
    enum class ThemeMode { Auto = 0, Dark = 1, Light = 2 };
    Q_ENUM(ThemeMode)

    static LiquidGlassManager& instance();

    void init();

    // Appearance settings
    ThemeMode themeMode() const;
    void setThemeMode(ThemeMode mode);

    bool isEnabled() const;
    void setEnabled(bool enabled);

    int glassOpacity() const; // 55..95 (%)
    void setGlassOpacity(int percent);

    QString accentPreset() const;
    void setAccentPreset(const QString& presetId);
    QColor accentColor(bool dark) const;
    static const QVector<AccentPreset>& accentPresets();

    bool animationsEnabled() const;
    void setAnimationsEnabled(bool enabled);

    int animationDurationMs() const;
    void setAnimationDurationMs(int ms);
    int effectiveAnimDuration(int baseMs) const;

    // Explorer & behavior settings
    int rowDensity() const;
    void setRowDensity(int px);

    int iconSize() const;
    void setIconSize(int px);

    bool confirmDelete() const;
    void setConfirmDelete(bool confirm);

    bool startSplit() const;
    void setStartSplit(bool split);

    // MCP AI server settings
    bool mcpTcpEnabled() const;
    void setMcpTcpEnabled(bool enabled);

    quint16 mcpPort() const;
    void setMcpPort(quint16 port);

    bool mcpReadOnly() const;
    void setMcpReadOnly(bool readOnly);

    bool isDarkEffective() const;
    static bool isDarkTheme();

    void applyToWindow(QWidget* window, bool enabled) const;
    void paintGlassBackdrop(QPainter& painter,
                            const QRect& rect,
                            bool dark,
                            bool glassEnabled,
                            int radius = 0) const;

    QString buildStyleSheet(bool dark, bool glassEnabled) const;

signals:
    void glassChanged(bool enabled);
    void appearanceChanged();
    void mcpConfigChanged();

private:
    explicit LiquidGlassManager(QObject* parent = nullptr);
    ~LiquidGlassManager() override = default;

    LiquidGlassManager(const LiquidGlassManager&) = delete;
    LiquidGlassManager& operator=(const LiquidGlassManager&) = delete;

    ThemeMode m_themeMode         = ThemeMode::Auto;
    bool      m_enabled           = true;
    int       m_glassOpacity      = 82;
    QString   m_accentPreset      = QStringLiteral("ocean");
    bool      m_animationsEnabled = true;
    int       m_animDurationMs    = 200;
    int       m_rowDensity        = 34;
    int       m_iconSize          = 48;
    bool      m_confirmDelete     = true;
    bool      m_startSplit        = false;
    bool      m_mcpTcpEnabled     = false;
    quint16   m_mcpPort           = 47291;
    bool      m_mcpReadOnly       = true;
};

/// Configurable keyboard shortcuts (Dolphin-compatible defaults)
class ShortcutManager : public QObject {
    Q_OBJECT
public:
    static ShortcutManager& instance();

    void init();
    QKeySequence sequence(const QString& actionId) const;
    void setSequence(const QString& actionId, const QKeySequence& seq);
    void resetDefaults();

    static const QVector<ShortcutEntry>& entries();

signals:
    void shortcutsChanged();

private:
    explicit ShortcutManager(QObject* parent = nullptr);
    ~ShortcutManager() override = default;

    QMap<QString, QKeySequence> m_map;
};

/// Persisted Cloud Services (Google Drive, MEGA, Proton Drive, OneDrive, etc.)
class CloudServiceRegistry : public QObject {
    Q_OBJECT
public:
    static CloudServiceRegistry& instance();

    void init();
    const QVector<CloudServiceEntry>& services() const;
    void addService(const CloudServiceEntry& entry);
    void removeService(const QString& id);

    static QStringList supportedProviders();
    static QString providerDisplayName(const QString& providerId);

signals:
    void servicesChanged();

private:
    explicit CloudServiceRegistry(QObject* parent = nullptr);
    ~CloudServiceRegistry() override = default;

    void save() const;
    QVector<CloudServiceEntry> m_services;
};

/// Crisp monochrome 1.4px-stroke Fluent vector icons
QIcon fluentIcon(const QString& name, const QColor& color, int size = 18);

/// Animated Windows 11 pill toggle switch for Settings rows
class FluentToggleSwitch : public QAbstractButton {
    Q_OBJECT
    Q_PROPERTY(qreal knobPos READ knobPos WRITE setKnobPos)
public:
    explicit FluentToggleSwitch(QWidget* parent = nullptr);

    QSize sizeHint() const override;
    qreal knobPos() const { return m_knobPos; }
    void setKnobPos(qreal p);

protected:
    void paintEvent(QPaintEvent* event) override;
    void nextCheckState() override;

private:
    qreal m_knobPos = 0.0;
};

/// Builds a QMimeData containing local file URLs from any view/proxy backed by QFileSystemModel
QMimeData* buildLocalFileMimeData(const QAbstractItemView* view);

/// Seamless full-row pill tree view with full inside↔outside drag & drop
class FluentTreeView : public QTreeView {
    Q_OBJECT
public:
    explicit FluentTreeView(QWidget* parent = nullptr);

protected:
    void drawRow(QPainter* painter,
                 const QStyleOptionViewItem& options,
                 const QModelIndex& index) const override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;

private:
    QPersistentModelIndex m_hoveredIndex;
};

/// Icon-mode file view with full inside↔outside drag & drop
class FluentListView : public QListView {
    Q_OBJECT
public:
    explicit FluentListView(QWidget* parent = nullptr);

protected:
    void startDrag(Qt::DropActions supportedActions) override;
};

class FluentSidebarDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit FluentSidebarDelegate(QObject* parent = nullptr);

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;
};

} // namespace PandaManager
