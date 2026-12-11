// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QDialog>
#include <QImage>
#include <QMimeDatabase>
#include <QString>
#include <QStringList>

class QAudioOutput;
class QComboBox;
class QLabel;
class QLineEdit;
class QMediaPlayer;
class QPaintEvent;
class QPlainTextEdit;
class QPropertyAnimation;
class QPushButton;
class QScrollArea;
class QShowEvent;
class QSlider;
class QStackedWidget;
class QToolButton;
class QVideoWidget;

namespace PandaManager {

/// Unified Media Player (VLC-class) + RAW/Image Viewer & Editor +
/// Text/Code Atomic Editor + Binary Hex/SHA-256 Inspector.
class MediaStudioDialog : public QDialog {
    Q_OBJECT
public:
    explicit MediaStudioDialog(QWidget* parent = nullptr);
    ~MediaStudioDialog() override;

    void openFile(const QString& filePath);
    void showWithAnimation();
    void retranslateUi();
    void applyTheme();

public slots:
    void hideWithAnimation();

signals:
    void closedDialog();

protected:
    void showEvent(QShowEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void buildImagePage();
    void buildTextPage();
    void buildMediaPage();
    void buildBinaryPage();

    void refreshImageView();
    void populateSiblings(const QString& filePath);
    void stepSibling(int delta);
    void updateMediaTracks();
    void toggleFullscreenMode();
    void saveTextFile();
    void saveImageFile();
    void findInText();

    static bool isTextLikeMime(const QString& mime, const QString& filePath);

    QMimeDatabase       m_mimeDb;
    QPropertyAnimation* m_opacityAnim = nullptr;
    QStackedWidget*     m_stack       = nullptr;

    // 0: Image & RAW editor
    QWidget*     m_imagePage    = nullptr;
    QScrollArea* m_imgScroll    = nullptr;
    QLabel*      m_imgLabel     = nullptr;
    QImage       m_rawImage;
    double       m_zoomFactor   = 1.0;
    bool         m_fitToWindow  = true;
    bool         m_imgDirty     = false;
    QToolButton* m_btnZoomOut   = nullptr;
    QToolButton* m_btnZoomIn    = nullptr;
    QToolButton* m_btnFit       = nullptr;
    QToolButton* m_btnRotL      = nullptr;
    QToolButton* m_btnRotR      = nullptr;
    QToolButton* m_btnFlipH     = nullptr;
    QPushButton* m_btnSaveImg   = nullptr;

    // 1: Text & Code editor
    QWidget*        m_textPage    = nullptr;
    QPlainTextEdit* m_textEdit    = nullptr;
    QLineEdit*      m_findInput   = nullptr;
    QPushButton*    m_btnFindNext = nullptr;
    QPushButton*    m_btnSaveTxt  = nullptr;
    QLabel*         m_txtDirtyLbl = nullptr;

    // 2: Video & Audio VLC-style studio
    QWidget*      m_mediaPage      = nullptr;
    QVideoWidget* m_videoWidget    = nullptr;
    QWidget*      m_audioArtBox    = nullptr;
    QLabel*       m_coverLabel     = nullptr;
    QLabel*       m_tagLabel       = nullptr;
    QMediaPlayer* m_player         = nullptr;
    QAudioOutput* m_audioOutput    = nullptr;
    QToolButton*  m_btnPrevMedia   = nullptr;
    QToolButton*  m_btnBack10      = nullptr;
    QToolButton*  m_playPauseBtn   = nullptr;
    QToolButton*  m_btnFwd10       = nullptr;
    QToolButton*  m_btnNextMedia   = nullptr;
    QSlider*      m_seekSlider     = nullptr;
    QLabel*       m_timeLabel      = nullptr;
    QToolButton*  m_btnMute        = nullptr;
    QSlider*      m_volSlider      = nullptr;
    QComboBox*    m_speedCombo     = nullptr;
    QComboBox*    m_audioTrackBox  = nullptr;
    QComboBox*    m_subTrackBox    = nullptr;
    QToolButton*  m_btnLoop        = nullptr;
    QToolButton*  m_btnFullscreen  = nullptr;
    bool          m_isFullscreen   = false;
    bool          m_muted          = false;

    // 3: Binary / Hex & SHA-256 inspector
    QWidget*        m_binaryPage   = nullptr;
    QPlainTextEdit* m_hexView      = nullptr;
    QPushButton*    m_btnCalcHash  = nullptr;
    QLabel*         m_hashLabel    = nullptr;

    // Bottom status bar
    QLabel*      m_fileInfoLabel = nullptr;
    QPushButton* m_closeBtn      = nullptr;

    QString     m_currentFile;
    QStringList m_mediaSiblings;
    int         m_siblingIndex = -1;
};

} // namespace PandaManager
