// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QDialog>
#include <QList>
#include <QMap>
#include <QString>

class QComboBox;
class QGraphicsOpacityEffect;
class QKeySequenceEdit;
class QLabel;
class QListWidget;
class QPaintEvent;
class QPlainTextEdit;
class QPropertyAnimation;
class QPushButton;
class QShowEvent;
class QSlider;
class QStackedWidget;
class QToolButton;

namespace PandaManager {

class FluentToggleSwitch;
class McpServer;

/// Modal dialog to add native Cloud / WebDAV / Remote folders (zero rclone needed).
class AddCloudServiceDialog : public QDialog {
    Q_OBJECT
public:
    explicit AddCloudServiceDialog(QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
};

/// Standalone Settings window — strictly Text Left, Controls/Buttons Right on every row.
class SettingsWindow : public QDialog {
    Q_OBJECT
public:
    explicit SettingsWindow(McpServer* mcpServer, QWidget* parent = nullptr);

    void openSection(int index);
    void showWithAnimation();
    void syncFromManagers();
    void syncViewState(bool iconsMode, bool showHidden);
    void retranslateUi();
    void applyTheme();

signals:
    void viewModeChangedFromSettings(bool iconsMode);
    void hiddenFilesChangedFromSettings(bool showHidden);

protected:
    void showEvent(QShowEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    QWidget* buildAppearancePage();
    QWidget* buildExplorerPage();
    QWidget* buildShortcutsPage();
    QWidget* buildCloudPage();
    QWidget* buildMcpPage();
    QWidget* buildLanguagePage();
    QWidget* buildAboutPage();

    void refreshCloudList();
    void refreshMcpStatus();
    void updateAccentSwatches();
    void switchPage(int idx);

    McpServer*              m_mcpServer  = nullptr;
    QListWidget*            m_navList    = nullptr;
    QStackedWidget*         m_pages      = nullptr;
    QGraphicsOpacityEffect* m_pageEffect = nullptr;
    QPropertyAnimation*     m_pageAnim   = nullptr;
    QPropertyAnimation*     m_winAnim    = nullptr;
    bool                    m_syncing    = false;

    // Appearance
    QLabel*             m_appearanceTitle = nullptr;
    QLabel*             m_themeLabel      = nullptr;
    QComboBox*          m_themeCombo      = nullptr;
    QLabel*             m_glassLabel      = nullptr;
    FluentToggleSwitch* m_glassSwitch     = nullptr;
    QLabel*             m_opacityLabel    = nullptr;
    QSlider*            m_opacitySlider   = nullptr;
    QLabel*             m_opacityValue    = nullptr;
    QLabel*             m_accentLabel     = nullptr;
    QList<QToolButton*> m_accentButtons;
    QLabel*             m_animLabel       = nullptr;
    FluentToggleSwitch* m_animSwitch      = nullptr;
    QLabel*             m_animSpeedLabel  = nullptr;
    QComboBox*          m_animSpeedCombo  = nullptr;

    // Explorer
    QLabel*             m_explorerTitle       = nullptr;
    QLabel*             m_viewLabel           = nullptr;
    QComboBox*          m_viewCombo           = nullptr;
    QLabel*             m_densityLabel        = nullptr;
    QComboBox*          m_densityCombo        = nullptr;
    QLabel*             m_iconSizeLabel       = nullptr;
    QComboBox*          m_iconSizeCombo       = nullptr;
    QLabel*             m_hiddenLabel         = nullptr;
    FluentToggleSwitch* m_hiddenSwitch        = nullptr;
    QLabel*             m_confirmDeleteLabel  = nullptr;
    FluentToggleSwitch* m_confirmDeleteSwitch = nullptr;
    QLabel*             m_startSplitLabel     = nullptr;
    FluentToggleSwitch* m_startSplitSwitch    = nullptr;

    // Shortcuts
    QLabel*                          m_shortcutsTitle = nullptr;
    QPushButton*                     m_btnResetSc     = nullptr;
    QMap<QString, QLabel*>           m_scLabels;
    QMap<QString, QKeySequenceEdit*> m_scEdits;

    // Cloud (zero-idle on-demand + adaptive 15m/7d timer)
    QLabel*             m_cloudTitle         = nullptr;
    QLabel*             m_cloudAdaptiveLabel = nullptr;
    QLabel*             m_cloudAdaptiveSub   = nullptr;
    FluentToggleSwitch* m_cloudAdaptiveSw    = nullptr;
    QListWidget*        m_cloudList          = nullptr;
    QLabel*             m_cloudActionLabel   = nullptr;
    QPushButton*        m_btnToggleCloud     = nullptr;
    QPushButton*        m_btnAddCloud        = nullptr;
    QPushButton*        m_btnDelCloud        = nullptr;

    // MCP
    QLabel*             m_mcpTitle      = nullptr;
    QLabel*             m_mcpTcpLabel   = nullptr;
    FluentToggleSwitch* m_mcpTcpSwitch  = nullptr;
    QLabel*             m_mcpRoLabel    = nullptr;
    FluentToggleSwitch* m_mcpRoSwitch   = nullptr;
    QLabel*             m_mcpStatusLbl  = nullptr;
    QPlainTextEdit*     m_mcpConfigEdit = nullptr;
    QPushButton*        m_btnCopyMcp    = nullptr;

    // Language
    QLabel*    m_languageTitle = nullptr;
    QLabel*    m_languageLabel = nullptr;
    QComboBox* m_langCombo     = nullptr;

    // About
    QLabel*      m_aboutTitle   = nullptr;
    QLabel*      m_aboutSummary = nullptr;
    QPushButton* m_githubBtn    = nullptr;
    QPushButton* m_kofiBtn      = nullptr;
};

} // namespace PandaManager
