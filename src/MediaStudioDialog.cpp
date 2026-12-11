// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "MediaStudioDialog.hpp"
#include "LiquidGlassStyle.hpp"
#include "MediaPreviewEngine.hpp"
#include "NativeMediaReader.hpp"
#include "SafeFileOps.hpp"
#include "TranslationManager.hpp"

#include <QAudioOutput>
#include <QBuffer>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QEasingCurve>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSlider>
#include <QStackedWidget>
#include <QStyle>
#include <QTextCursor>
#include <QToolButton>
#include <QTransform>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <algorithm>

namespace PandaManager {

MediaStudioDialog::MediaStudioDialog(QWidget* parent)
    : QDialog(parent)
{
    setMinimumSize(880, 620);
    resize(1020, 700);
    setAttribute(Qt::WA_DeleteOnClose, false);
    setModal(false);
    setWindowFlags(Qt::Dialog | Qt::WindowCloseButtonHint | Qt::WindowMaximizeButtonHint);

    m_opacityAnim = new QPropertyAnimation(this, "windowOpacity", this);
    m_opacityAnim->setEasingCurve(QEasingCurve::OutQuart);

    m_stack = new QStackedWidget(this);
    buildImagePage();
    buildTextPage();
    buildMediaPage();
    buildBinaryPage();

    m_stack->addWidget(m_imagePage);  // 0
    m_stack->addWidget(m_textPage);   // 1
    m_stack->addWidget(m_mediaPage);  // 2
    m_stack->addWidget(m_binaryPage); // 3

    m_fileInfoLabel = new QLabel(this);
    m_fileInfoLabel->setObjectName(QStringLiteral("MutedLabel"));
    m_closeBtn = new QPushButton(this);
    connect(m_closeBtn, &QPushButton::clicked, this, &MediaStudioDialog::hideWithAnimation);

    auto* bottomBar = new QWidget(this);
    auto* bottomLay = new QHBoxLayout(bottomBar);
    bottomLay->setContentsMargins(6, 2, 6, 2);
    bottomLay->addWidget(m_fileInfoLabel, 1);
    bottomLay->addWidget(m_closeBtn);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(14, 14, 14, 12);
    root->setSpacing(8);
    root->addWidget(m_stack, 1);
    root->addWidget(bottomBar);

    auto* escKey = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escKey, &QShortcut::activated, this, [this] {
        if (m_isFullscreen) {
            toggleFullscreenMode();
        } else {
            hideWithAnimation();
        }
    });

    retranslateUi();
    applyTheme();
}

MediaStudioDialog::~MediaStudioDialog()
{
    if (m_player) {
        m_player->stop();
    }
}

void MediaStudioDialog::buildImagePage()
{
    m_imagePage = new QWidget(this);
    auto* lay = new QVBoxLayout(m_imagePage);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);

    auto* bar = new QHBoxLayout();
    bar->setSpacing(6);
    m_btnZoomOut = new QToolButton(m_imagePage);
    m_btnZoomOut->setText(QStringLiteral("−"));
    m_btnZoomIn = new QToolButton(m_imagePage);
    m_btnZoomIn->setText(QStringLiteral("+"));
    m_btnFit = new QToolButton(m_imagePage);
    m_btnFit->setText(QStringLiteral("Fit"));
    m_btnRotL = new QToolButton(m_imagePage);
    m_btnRotL->setText(QStringLiteral("↺ 90°"));
    m_btnRotR = new QToolButton(m_imagePage);
    m_btnRotR->setText(QStringLiteral("↻ 90°"));
    m_btnFlipH = new QToolButton(m_imagePage);
    m_btnFlipH->setText(QStringLiteral("⇄"));
    m_btnSaveImg = new QPushButton(m_imagePage);
    m_btnSaveImg->setObjectName(QStringLiteral("PrimaryButton"));
    m_btnSaveImg->setEnabled(false);

    bar->addWidget(m_btnZoomOut);
    bar->addWidget(m_btnZoomIn);
    bar->addWidget(m_btnFit);
    bar->addWidget(m_btnRotL);
    bar->addWidget(m_btnRotR);
    bar->addWidget(m_btnFlipH);
    bar->addStretch(1);
    bar->addWidget(m_btnSaveImg);

    m_imgScroll = new QScrollArea(m_imagePage);
    m_imgScroll->setWidgetResizable(true);
    m_imgScroll->setAlignment(Qt::AlignCenter);
    m_imgScroll->setFrameShape(QFrame::NoFrame);

    m_imgLabel = new QLabel(m_imgScroll);
    m_imgLabel->setAlignment(Qt::AlignCenter);
    m_imgScroll->setWidget(m_imgLabel);

    lay->addLayout(bar);
    lay->addWidget(m_imgScroll, 1);

    connect(m_btnZoomIn, &QToolButton::clicked, this, [this] {
        m_fitToWindow = false;
        m_zoomFactor = std::min(6.0, m_zoomFactor * 1.25);
        refreshImageView();
    });
    connect(m_btnZoomOut, &QToolButton::clicked, this, [this] {
        m_fitToWindow = false;
        m_zoomFactor = std::max(0.15, m_zoomFactor * 0.8);
        refreshImageView();
    });
    connect(m_btnFit, &QToolButton::clicked, this, [this] {
        m_fitToWindow = true;
        m_zoomFactor = 1.0;
        refreshImageView();
    });
    connect(m_btnRotL, &QToolButton::clicked, this, [this] {
        if (m_rawImage.isNull()) return;
        QTransform tf;
        tf.rotate(-90.0);
        m_rawImage = m_rawImage.transformed(tf, Qt::SmoothTransformation);
        m_imgDirty = true;
        m_btnSaveImg->setEnabled(true);
        refreshImageView();
    });
    connect(m_btnRotR, &QToolButton::clicked, this, [this] {
        if (m_rawImage.isNull()) return;
        QTransform tf;
        tf.rotate(90.0);
        m_rawImage = m_rawImage.transformed(tf, Qt::SmoothTransformation);
        m_imgDirty = true;
        m_btnSaveImg->setEnabled(true);
        refreshImageView();
    });
    connect(m_btnFlipH, &QToolButton::clicked, this, [this] {
        if (m_rawImage.isNull()) return;
        m_rawImage = m_rawImage.flipped(Qt::Horizontal);
        m_imgDirty = true;
        m_btnSaveImg->setEnabled(true);
        refreshImageView();
    });
    connect(m_btnSaveImg, &QPushButton::clicked, this, &MediaStudioDialog::saveImageFile);
}

void MediaStudioDialog::buildTextPage()
{
    m_textPage = new QWidget(this);
    auto* lay = new QVBoxLayout(m_textPage);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);

    auto* bar = new QHBoxLayout();
    bar->setSpacing(6);
    m_findInput = new QLineEdit(m_textPage);
    m_findInput->setMaximumWidth(240);
    m_btnFindNext = new QPushButton(m_textPage);
    m_txtDirtyLbl = new QLabel(m_textPage);
    m_txtDirtyLbl->setObjectName(QStringLiteral("MutedLabel"));
    m_btnSaveTxt = new QPushButton(m_textPage);
    m_btnSaveTxt->setObjectName(QStringLiteral("PrimaryButton"));
    m_btnSaveTxt->setEnabled(false);

    bar->addWidget(m_findInput);
    bar->addWidget(m_btnFindNext);
    bar->addStretch(1);
    bar->addWidget(m_txtDirtyLbl);
    bar->addWidget(m_btnSaveTxt);

    m_textEdit = new QPlainTextEdit(m_textPage);
    m_textEdit->setFont(QFont(QStringLiteral("Monospace"), 10));
    m_textEdit->setLineWrapMode(QPlainTextEdit::NoWrap);

    lay->addLayout(bar);
    lay->addWidget(m_textEdit, 1);

    connect(m_textEdit, &QPlainTextEdit::modificationChanged, this, [this](bool dirty) {
        m_btnSaveTxt->setEnabled(dirty);
        m_txtDirtyLbl->setText(dirty ? QStringLiteral("●") : QString());
    });
    connect(m_btnSaveTxt, &QPushButton::clicked, this, &MediaStudioDialog::saveTextFile);
    connect(m_btnFindNext, &QPushButton::clicked, this, &MediaStudioDialog::findInText);
    connect(m_findInput, &QLineEdit::returnPressed, this, &MediaStudioDialog::findInText);

    auto* saveSc = new QShortcut(QKeySequence::Save, m_textPage);
    saveSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(saveSc, &QShortcut::activated, this, &MediaStudioDialog::saveTextFile);

    auto* findSc = new QShortcut(QKeySequence::Find, m_textPage);
    findSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findSc, &QShortcut::activated, m_findInput, [this] {
        m_findInput->setFocus();
        m_findInput->selectAll();
    });
}

void MediaStudioDialog::buildMediaPage()
{
    m_mediaPage = new QWidget(this);
    auto* lay = new QVBoxLayout(m_mediaPage);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    // Video output
    m_videoWidget = new QVideoWidget(m_mediaPage);
    m_videoWidget->setStyleSheet(QStringLiteral("background: #0b0d12; border-radius: 10px;"));
    m_videoWidget->setMinimumHeight(340);

    // Audio cover + TagLib panel
    m_audioArtBox = new QWidget(m_mediaPage);
    auto* artLay = new QHBoxLayout(m_audioArtBox);
    artLay->setContentsMargins(20, 20, 20, 20);
    artLay->setSpacing(20);
    m_coverLabel = new QLabel(m_audioArtBox);
    m_coverLabel->setFixedSize(220, 220);
    m_coverLabel->setAlignment(Qt::AlignCenter);
    m_tagLabel = new QLabel(m_audioArtBox);
    m_tagLabel->setWordWrap(true);
    m_tagLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    artLay->addStretch(1);
    artLay->addWidget(m_coverLabel);
    artLay->addWidget(m_tagLabel, 1);
    artLay->addStretch(1);
    m_audioArtBox->hide();

    m_player = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    m_audioOutput->setVolume(0.85f);
    m_player->setAudioOutput(m_audioOutput);
    m_player->setVideoOutput(m_videoWidget);

    // Seek bar row
    auto* seekRow = new QHBoxLayout();
    seekRow->setSpacing(8);
    m_seekSlider = new QSlider(Qt::Horizontal, m_mediaPage);
    m_seekSlider->setRange(0, 0);
    m_timeLabel = new QLabel(QStringLiteral("0:00 / 0:00"), m_mediaPage);
    m_timeLabel->setMinimumWidth(96);
    m_timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    seekRow->addWidget(m_seekSlider, 1);
    seekRow->addWidget(m_timeLabel);

    // Transport + Track controls row
    auto* ctrlRow = new QHBoxLayout();
    ctrlRow->setSpacing(6);

    m_btnPrevMedia = new QToolButton(m_mediaPage);
    m_btnPrevMedia->setText(QStringLiteral("⏮"));
    m_btnBack10 = new QToolButton(m_mediaPage);
    m_btnBack10->setText(QStringLiteral("-10s"));
    m_playPauseBtn = new QToolButton(m_mediaPage);
    m_playPauseBtn->setText(QStringLiteral("▶"));
    m_playPauseBtn->setMinimumWidth(40);
    m_btnFwd10 = new QToolButton(m_mediaPage);
    m_btnFwd10->setText(QStringLiteral("+10s"));
    m_btnNextMedia = new QToolButton(m_mediaPage);
    m_btnNextMedia->setText(QStringLiteral("⏭"));

    m_btnMute = new QToolButton(m_mediaPage);
    m_btnMute->setCheckable(true);
    m_volSlider = new QSlider(Qt::Horizontal, m_mediaPage);
    m_volSlider->setRange(0, 100);
    m_volSlider->setValue(85);
    m_volSlider->setMaximumWidth(100);

    m_speedCombo = new QComboBox(m_mediaPage);
    m_speedCombo->setMinimumWidth(72);
    m_speedCombo->addItem(QStringLiteral("0.5x"), 0.5);
    m_speedCombo->addItem(QStringLiteral("0.75x"), 0.75);
    m_speedCombo->addItem(QStringLiteral("1.0x"), 1.0);
    m_speedCombo->addItem(QStringLiteral("1.25x"), 1.25);
    m_speedCombo->addItem(QStringLiteral("1.5x"), 1.5);
    m_speedCombo->addItem(QStringLiteral("2.0x"), 2.0);
    m_speedCombo->setCurrentIndex(2);

    m_audioTrackBox = new QComboBox(m_mediaPage);
    m_audioTrackBox->setMinimumWidth(100);
    m_subTrackBox = new QComboBox(m_mediaPage);
    m_subTrackBox->setMinimumWidth(100);

    m_btnLoop = new QToolButton(m_mediaPage);
    m_btnLoop->setText(QStringLiteral("⟳"));
    m_btnLoop->setCheckable(true);

    m_btnFullscreen = new QToolButton(m_mediaPage);
    m_btnFullscreen->setText(QStringLiteral("⛶"));

    ctrlRow->addWidget(m_btnPrevMedia);
    ctrlRow->addWidget(m_btnBack10);
    ctrlRow->addWidget(m_playPauseBtn);
    ctrlRow->addWidget(m_btnFwd10);
    ctrlRow->addWidget(m_btnNextMedia);
    ctrlRow->addSpacing(8);
    ctrlRow->addWidget(m_btnMute);
    ctrlRow->addWidget(m_volSlider);
    ctrlRow->addStretch(1);
    ctrlRow->addWidget(m_speedCombo);
    ctrlRow->addWidget(m_audioTrackBox);
    ctrlRow->addWidget(m_subTrackBox);
    ctrlRow->addWidget(m_btnLoop);
    ctrlRow->addWidget(m_btnFullscreen);

    lay->addWidget(m_videoWidget, 1);
    lay->addWidget(m_audioArtBox, 1);
    lay->addLayout(seekRow);
    lay->addLayout(ctrlRow);

    connect(m_playPauseBtn, &QToolButton::clicked, this, [this] {
        if (m_player->playbackState() == QMediaPlayer::PlayingState) {
            m_player->pause();
        } else {
            m_player->play();
        }
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) {
        m_playPauseBtn->setText(s == QMediaPlayer::PlayingState ? QStringLiteral("⏸") : QStringLiteral("▶"));
    });
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 dur) {
        m_seekSlider->setRange(0, static_cast<int>(dur / 1000));
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (!m_seekSlider->isSliderDown()) {
            m_seekSlider->blockSignals(true);
            m_seekSlider->setValue(static_cast<int>(pos / 1000));
            m_seekSlider->blockSignals(false);
        }
        const int sec = static_cast<int>(pos / 1000);
        const int dur = static_cast<int>(m_player->duration() / 1000);
        m_timeLabel->setText(QStringLiteral("%1:%2 / %3:%4")
            .arg(sec / 60).arg(sec % 60, 2, 10, QLatin1Char('0'))
            .arg(dur / 60).arg(dur % 60, 2, 10, QLatin1Char('0')));
    });
    connect(m_seekSlider, &QSlider::sliderMoved, m_player, [this](int v) {
        m_player->setPosition(static_cast<qint64>(v) * 1000);
    });
    connect(m_btnBack10, &QToolButton::clicked, this, [this] {
        m_player->setPosition(qMax<qint64>(0, m_player->position() - 10000));
    });
    connect(m_btnFwd10, &QToolButton::clicked, this, [this] {
        m_player->setPosition(qMin<qint64>(m_player->duration(), m_player->position() + 10000));
    });
    connect(m_btnPrevMedia, &QToolButton::clicked, this, [this] { stepSibling(-1); });
    connect(m_btnNextMedia, &QToolButton::clicked, this, [this] { stepSibling(1); });

    connect(m_volSlider, &QSlider::valueChanged, this, [this](int v) {
        m_audioOutput->setVolume(static_cast<float>(v) / 100.0f);
    });
    connect(m_btnMute, &QToolButton::toggled, this, [this](bool muted) {
        m_muted = muted;
        m_audioOutput->setMuted(muted);
    });
    connect(m_speedCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0) {
            m_player->setPlaybackRate(m_speedCombo->itemData(idx).toDouble());
        }
    });
    connect(m_btnLoop, &QToolButton::toggled, this, [this](bool on) {
        m_player->setLoops(on ? QMediaPlayer::Infinite : QMediaPlayer::Once);
    });
    connect(m_btnFullscreen, &QToolButton::clicked, this, &MediaStudioDialog::toggleFullscreenMode);
    connect(m_player, &QMediaPlayer::tracksChanged, this, &MediaStudioDialog::updateMediaTracks);
    connect(m_audioTrackBox, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0) {
            m_player->setActiveAudioTrack(m_audioTrackBox->itemData(idx).toInt());
        }
    });
    connect(m_subTrackBox, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0) {
            m_player->setActiveSubtitleTrack(m_subTrackBox->itemData(idx).toInt());
        }
    });
}

void MediaStudioDialog::buildBinaryPage()
{
    m_binaryPage = new QWidget(this);
    auto* lay = new QVBoxLayout(m_binaryPage);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    auto* top = new QHBoxLayout();
    m_btnCalcHash = new QPushButton(m_binaryPage);
    m_hashLabel = new QLabel(m_binaryPage);
    m_hashLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_hashLabel->setObjectName(QStringLiteral("MutedLabel"));
    top->addWidget(m_btnCalcHash);
    top->addWidget(m_hashLabel, 1);

    m_hexView = new QPlainTextEdit(m_binaryPage);
    m_hexView->setReadOnly(true);
    m_hexView->setFont(QFont(QStringLiteral("Monospace"), 10));

    lay->addLayout(top);
    lay->addWidget(m_hexView, 1);

    connect(m_btnCalcHash, &QPushButton::clicked, this, [this] {
        if (m_currentFile.isEmpty()) return;
        const QString sha = SafeFileOps::computeSha256(m_currentFile);
        m_hashLabel->setText(sha.isEmpty() ? QStringLiteral("N/A")
                                           : QStringLiteral("SHA-256: ") + sha);
    });
}

void MediaStudioDialog::openFile(const QString& filePath)
{
    m_player->stop();
    m_currentFile = filePath;
    m_imgDirty = false;
    m_btnSaveImg->setEnabled(false);

    const QFileInfo fi(filePath);
    setWindowTitle(fi.fileName());

    m_fileInfoLabel->setText(trKey("ql.info_fmt")
        .arg(fi.fileName(),
             SafeFileOps::formatByteSize(fi.size()),
             fi.lastModified().toString(QStringLiteral("dd/MM/yyyy HH:mm"))));

    const QString mime = m_mimeDb.mimeTypeForFile(filePath).name();
    const auto mediaType = MediaPreviewEngine::classify(filePath);

    // 1. Video / Audio (VLC-class player)
    if (mediaType == MediaPreviewEngine::MediaType::Video
        || mediaType == MediaPreviewEngine::MediaType::Audio
        || mime.startsWith(QStringLiteral("video/"))
        || mime.startsWith(QStringLiteral("audio/"))) {
        populateSiblings(filePath);
        const bool isAudioOnly = (mediaType == MediaPreviewEngine::MediaType::Audio)
                                 || mime.startsWith(QStringLiteral("audio/"));
        m_videoWidget->setVisible(!isAudioOnly);
        m_audioArtBox->setVisible(isAudioOnly);

        if (isAudioOnly) {
            const NativeAudioTags tags = NativeMediaReader::readAudioTags(filePath);
            if (!tags.coverArt.isEmpty()) {
                QPixmap art;
                art.loadFromData(tags.coverArt);
                m_coverLabel->setPixmap(art.scaled(210, 210, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            } else {
                const QColor acc = LiquidGlassManager::instance().accentColor(
                    LiquidGlassManager::instance().isDarkEffective());
                m_coverLabel->setPixmap(fluentIcon(QStringLiteral("music"), acc, 80).pixmap(80, 80));
            }
            const QString title = tags.title.isEmpty() ? fi.completeBaseName() : tags.title;
            const QString artist = tags.artist.isEmpty() ? QStringLiteral("—") : tags.artist;
            const QString album = tags.album.isEmpty() ? QStringLiteral("—") : tags.album;
            const QString spec = (tags.sampleRate > 0)
                ? QStringLiteral("%1 Hz • %2 ch").arg(tags.sampleRate).arg(tags.channels)
                : fi.suffix().toUpper();
            m_tagLabel->setText(QStringLiteral("<h3>%1</h3><p><b>%2</b><br>%3<br><br>%4</p>")
                .arg(title.toHtmlEscaped(), artist.toHtmlEscaped(), album.toHtmlEscaped(), spec));
        }

        m_player->setSource(QUrl::fromLocalFile(filePath));
        m_player->setPlaybackRate(m_speedCombo->currentData().toDouble());
        m_player->play();
        m_stack->setCurrentIndex(2);
        return;
    }

    // 2. RAW Photo (NativeMediaReader) or Standard Image
    if (mediaType == MediaPreviewEngine::MediaType::RawPhoto) {
        const QImage rawImg = NativeMediaReader::extractRawPreview(filePath, 1600);
        if (!rawImg.isNull()) {
            m_rawImage = rawImg;
            m_fitToWindow = true;
            m_zoomFactor = 1.0;
            refreshImageView();
            m_stack->setCurrentIndex(0);
            return;
        }
    }
    if (mime.startsWith(QStringLiteral("image/")) || mediaType == MediaPreviewEngine::MediaType::Image) {
        QImageReader reader(filePath);
        reader.setAutoTransform(true);
        const QSize orig = reader.size();
        if (orig.isValid() && (orig.width() > 2400 || orig.height() > 2400)) {
            reader.setScaledSize(orig.scaled(QSize(2400, 2400), Qt::KeepAspectRatio));
        }
        m_rawImage = reader.read();
        if (!m_rawImage.isNull()) {
            m_fitToWindow = true;
            m_zoomFactor = 1.0;
            refreshImageView();
            m_stack->setCurrentIndex(0);
            return;
        }
    }

    // 3. Text / Code / Config Editor
    if (isTextLikeMime(mime, filePath)) {
        QFile f(filePath);
        if (f.open(QIODevice::ReadOnly)) {
            constexpr qint64 kLimit = 2 * 1024 * 1024; // 2 MB editable limit
            const QByteArray rawText = f.read(kLimit);
            m_textEdit->setPlainText(QString::fromUtf8(rawText));
            m_textEdit->document()->setModified(false);
            m_textEdit->setReadOnly(fi.size() > kLimit);
            m_btnSaveTxt->setEnabled(false);
            m_txtDirtyLbl->setText(fi.size() > kLimit ? trKey("ql.truncated") : QString());
            m_stack->setCurrentIndex(1);
            return;
        }
    }

    // 4. Binary / Hex Inspector
    m_hashLabel->setText(mime);
    QFile f(filePath);
    QString hexOut;
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray head = f.read(8192);
        for (int off = 0; off < head.size(); off += 16) {
            QString hexPart;
            QString ascPart;
            for (int j = 0; j < 16; ++j) {
                if (off + j < head.size()) {
                    const unsigned char c = static_cast<unsigned char>(head.at(off + j));
                    hexPart += QStringLiteral("%1 ").arg(c, 2, 16, QLatin1Char('0'));
                    ascPart += (c >= 32 && c < 127) ? QLatin1Char(static_cast<char>(c)) : QLatin1Char('.');
                } else {
                    hexPart += QStringLiteral("   ");
                }
            }
            hexOut += QStringLiteral("%1  %2 |%3|\n")
                .arg(off, 6, 16, QLatin1Char('0')).arg(hexPart, ascPart);
        }
    }
    m_hexView->setPlainText(hexOut);
    m_stack->setCurrentIndex(3);
}

bool MediaStudioDialog::isTextLikeMime(const QString& mime, const QString& filePath)
{
    if (mime.startsWith(QStringLiteral("text/"))
        || mime == QLatin1String("application/json")
        || mime == QLatin1String("application/xml")
        || mime == QLatin1String("application/x-shellscript")
        || mime == QLatin1String("application/javascript")
        || mime == QLatin1String("application/x-yaml")) {
        return true;
    }
    const QString ext = QFileInfo(filePath).suffix().toLower();
    static const QStringList kTextExts = {
        QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("json"), QStringLiteral("yaml"),
        QStringLiteral("yml"), QStringLiteral("toml"), QStringLiteral("ini"), QStringLiteral("conf"),
        QStringLiteral("cfg"), QStringLiteral("xml"), QStringLiteral("html"), QStringLiteral("css"),
        QStringLiteral("js"), QStringLiteral("ts"), QStringLiteral("py"), QStringLiteral("rs"),
        QStringLiteral("c"), QStringLiteral("cpp"), QStringLiteral("h"), QStringLiteral("hpp"),
        QStringLiteral("cmake"), QStringLiteral("sh"), QStringLiteral("log"), QStringLiteral("csv")
    };
    return kTextExts.contains(ext);
}

void MediaStudioDialog::refreshImageView()
{
    if (m_rawImage.isNull()) {
        return;
    }
    if (m_fitToWindow) {
        const QSize target = m_imgScroll->viewport()->size().expandedTo(QSize(720, 480));
        m_imgLabel->setPixmap(QPixmap::fromImage(
            m_rawImage.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    } else {
        const QSize scaled(
            qMax(16, static_cast<int>(m_rawImage.width() * m_zoomFactor)),
            qMax(16, static_cast<int>(m_rawImage.height() * m_zoomFactor)));
        m_imgLabel->setPixmap(QPixmap::fromImage(
            m_rawImage.scaled(scaled, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
}

void MediaStudioDialog::saveTextFile()
{
    if (m_currentFile.isEmpty() || m_textEdit->isReadOnly()) {
        return;
    }
    QString err;
    if (!SafeFileOps::atomicWriteFile(m_currentFile, m_textEdit->toPlainText().toUtf8(), &err)) {
        QMessageBox::warning(this, windowTitle(), err);
        return;
    }
    m_textEdit->document()->setModified(false);
}

void MediaStudioDialog::saveImageFile()
{
    if (m_currentFile.isEmpty() || m_rawImage.isNull() || !m_imgDirty) {
        return;
    }
    QByteArray outBytes;
    QBuffer buf(&outBytes);
    buf.open(QIODevice::WriteOnly);
    const QString ext = QFileInfo(m_currentFile).suffix().toUpper();
    const char* fmt = (ext == QLatin1String("JPG") || ext == QLatin1String("JPEG")) ? "JPEG"
                    : (ext == QLatin1String("WEBP") ? "WEBP" : "PNG");
    const QString targetPath = (QString::fromLatin1(fmt) == QLatin1String("PNG") && ext != QLatin1String("PNG"))
        ? SafeFileOps::uniqueDestinationPath(QFileInfo(m_currentFile).absolutePath(),
                                             QFileInfo(m_currentFile).completeBaseName() + QStringLiteral("_edited.png"))
        : m_currentFile;

    if (!m_rawImage.save(&buf, fmt, 92)) {
        return;
    }
    QString err;
    if (!SafeFileOps::atomicWriteFile(targetPath, outBytes, &err)) {
        QMessageBox::warning(this, windowTitle(), err);
        return;
    }
    m_imgDirty = false;
    m_btnSaveImg->setEnabled(false);
}

void MediaStudioDialog::findInText()
{
    const QString q = m_findInput->text();
    if (q.isEmpty()) {
        return;
    }
    if (!m_textEdit->find(q)) {
        QTextCursor c = m_textEdit->textCursor();
        c.movePosition(QTextCursor::Start);
        m_textEdit->setTextCursor(c);
        m_textEdit->find(q);
    }
}

void MediaStudioDialog::populateSiblings(const QString& filePath)
{
    m_mediaSiblings.clear();
    m_siblingIndex = -1;
    const QFileInfo fi(filePath);
    const auto entries = fi.dir().entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& entry : entries) {
        const auto t = MediaPreviewEngine::classify(entry.filePath());
        if (t == MediaPreviewEngine::MediaType::Video
            || t == MediaPreviewEngine::MediaType::Audio) {
            if (entry.filePath() == fi.filePath()) {
                m_siblingIndex = static_cast<int>(m_mediaSiblings.size());
            }
            m_mediaSiblings.append(entry.filePath());
        }
    }
    m_btnPrevMedia->setEnabled(m_mediaSiblings.size() > 1);
    m_btnNextMedia->setEnabled(m_mediaSiblings.size() > 1);
}

void MediaStudioDialog::stepSibling(int delta)
{
    if (m_mediaSiblings.isEmpty() || m_siblingIndex < 0) {
        return;
    }
    const int n = static_cast<int>(m_mediaSiblings.size());
    m_siblingIndex = (m_siblingIndex + delta + n) % n;
    openFile(m_mediaSiblings.at(m_siblingIndex));
}

void MediaStudioDialog::updateMediaTracks()
{
    m_audioTrackBox->blockSignals(true);
    m_audioTrackBox->clear();
    const auto aTracks = m_player->audioTracks();
    for (int i = 0; i < aTracks.size(); ++i) {
        QString label = aTracks.at(i).stringValue(QMediaMetaData::Language);
        if (label.isEmpty()) {
            label = QStringLiteral("Audio %1").arg(i + 1);
        }
        m_audioTrackBox->addItem(label, i);
    }
    m_audioTrackBox->setVisible(aTracks.size() > 1);
    m_audioTrackBox->blockSignals(false);

    m_subTrackBox->blockSignals(true);
    m_subTrackBox->clear();
    m_subTrackBox->addItem(QStringLiteral("Sub: Off"), -1);
    const auto sTracks = m_player->subtitleTracks();
    for (int i = 0; i < sTracks.size(); ++i) {
        QString label = sTracks.at(i).stringValue(QMediaMetaData::Language);
        if (label.isEmpty()) {
            label = QStringLiteral("Sub %1").arg(i + 1);
        }
        m_subTrackBox->addItem(label, i);
    }
    m_subTrackBox->setVisible(!sTracks.isEmpty());
    m_subTrackBox->blockSignals(false);
}

void MediaStudioDialog::toggleFullscreenMode()
{
    m_isFullscreen = !m_isFullscreen;
    if (m_isFullscreen) {
        showFullScreen();
    } else {
        showNormal();
    }
}

void MediaStudioDialog::keyPressEvent(QKeyEvent* event)
{
    if (m_stack->currentIndex() == 2) {
        switch (event->key()) {
        case Qt::Key_Space:
        case Qt::Key_K:
            m_playPauseBtn->click();
            return;
        case Qt::Key_J:
        case Qt::Key_Left:
            m_btnBack10->click();
            return;
        case Qt::Key_L:
        case Qt::Key_Right:
            m_btnFwd10->click();
            return;
        case Qt::Key_M:
            m_btnMute->toggle();
            return;
        case Qt::Key_F:
            toggleFullscreenMode();
            return;
        default:
            break;
        }
    }
    QDialog::keyPressEvent(event);
}

void MediaStudioDialog::retranslateUi()
{
    if (m_currentFile.isEmpty()) {
        setWindowTitle(trKey("ql.title"));
    }
    m_closeBtn->setText(trKey("ql.close"));
    m_playPauseBtn->setToolTip(trKey("ql.play_pause_tip"));
    m_btnSaveImg->setText(trKey("studio.save"));
    m_btnSaveTxt->setText(trKey("studio.save"));
    m_findInput->setPlaceholderText(trKey("studio.find_placeholder"));
    m_btnFindNext->setText(trKey("studio.find_next"));
    m_btnCalcHash->setText(trKey("studio.calc_sha256"));
    setAccessibleName(trKey("ql.title"));
}

void MediaStudioDialog::applyTheme()
{
    const auto& lg = LiquidGlassManager::instance();
    const bool dark = lg.isDarkEffective();
    const QColor fg = dark ? QColor(232, 237, 245) : QColor(34, 40, 50);
    setStyleSheet(lg.buildStyleSheet(dark, lg.isEnabled()));
    m_btnMute->setIcon(fluentIcon(QStringLiteral("volume"), fg, 16));
    m_btnSaveImg->setIcon(fluentIcon(QStringLiteral("save"), fg, 16));
    m_btnSaveTxt->setIcon(fluentIcon(QStringLiteral("save"), fg, 16));
}

void MediaStudioDialog::showWithAnimation()
{
    const int dur = LiquidGlassManager::instance().effectiveAnimDuration(170);
    m_opacityAnim->stop();
    disconnect(m_opacityAnim, &QPropertyAnimation::finished, this, nullptr);
    if (dur <= 0) {
        setWindowOpacity(1.0);
        show();
        raise();
        return;
    }
    setWindowOpacity(0.0);
    show();
    raise();
    m_opacityAnim->setDuration(dur);
    m_opacityAnim->setStartValue(0.0);
    m_opacityAnim->setEndValue(1.0);
    m_opacityAnim->start();
}

void MediaStudioDialog::hideWithAnimation()
{
    m_player->stop();
    const int dur = LiquidGlassManager::instance().effectiveAnimDuration(140);
    m_opacityAnim->stop();
    disconnect(m_opacityAnim, &QPropertyAnimation::finished, this, nullptr);
    if (dur <= 0) {
        hide();
        emit closedDialog();
        return;
    }
    connect(m_opacityAnim, &QPropertyAnimation::finished, this, [this] {
        hide();
        emit closedDialog();
    }, Qt::SingleShotConnection);
    m_opacityAnim->setDuration(dur);
    m_opacityAnim->setStartValue(windowOpacity());
    m_opacityAnim->setEndValue(0.0);
    m_opacityAnim->start();
}

void MediaStudioDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    LiquidGlassManager::instance().applyToWindow(
        this, LiquidGlassManager::instance().isEnabled());
}

void MediaStudioDialog::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    LiquidGlassManager::instance().paintGlassBackdrop(
        painter, rect(),
        LiquidGlassManager::instance().isDarkEffective(),
        LiquidGlassManager::instance().isEnabled(),
        12);
}

} // namespace PandaManager
