#include "MprisController.h"
#include "../playback/IPlaybackEngine.h"
#include "../playlist/PlaylistController.h"
#include "../settings/SettingsManager.h"
#include "PlatformWindowHelper.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QWidget>

#if defined(__linux__) && defined(HAVE_QT_DBUS)
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#endif

namespace Jonaki {

#if defined(__linux__) && defined(HAVE_QT_DBUS)
class MprisRootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes CONSTANT)

public:
    explicit MprisRootAdaptor(MprisController* parent) : QDBusAbstractAdaptor(parent), m_ctrl(parent) {}

    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("JonakiPlayer"); }
    QString desktopEntry() const { return QStringLiteral("org.jonakiplayer.JonakiPlayer"); }
    QStringList supportedUriSchemes() const { return {QStringLiteral("file"), QStringLiteral("http"), QStringLiteral("https")}; }
    QStringList supportedMimeTypes() const {
        return {QStringLiteral("video/mp4"), QStringLiteral("video/x-matroska"), QStringLiteral("audio/mpeg"), QStringLiteral("audio/flac")};
    }

public slots:
    void Raise() { if (m_ctrl) m_ctrl->Raise(); }
    void Quit() { if (m_ctrl) m_ctrl->Quit(); }

private:
    MprisController* m_ctrl = nullptr;
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate CONSTANT)
    Q_PROPERTY(double MaximumRate READ maximumRate CONSTANT)
    Q_PROPERTY(bool CanGoNext READ canGoNext CONSTANT)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious CONSTANT)
    Q_PROPERTY(bool CanPlay READ canPlay CONSTANT)
    Q_PROPERTY(bool CanPause READ canPause CONSTANT)
    Q_PROPERTY(bool CanSeek READ canSeek CONSTANT)
    Q_PROPERTY(bool CanControl READ canControl CONSTANT)

public:
    MprisPlayerAdaptor(MprisController* parent, IPlaybackEngine* engine, PlaylistController* playlist)
        : QDBusAbstractAdaptor(parent), m_ctrl(parent), m_engine(engine), m_playlist(playlist) {}

    QString playbackStatus() const {
        if (!m_engine) return QStringLiteral("Stopped");
        switch (m_engine->getState()) {
            case PlaybackState::Playing: return QStringLiteral("Playing");
            case PlaybackState::Paused:  return QStringLiteral("Paused");
            default:                     return QStringLiteral("Stopped");
        }
    }
    double rate() const { return m_engine ? m_engine->getSpeed() : 1.0; }
    void setRate(double r) { if (m_engine) m_engine->setSpeed(r); }
    double volume() const { return m_engine ? (m_engine->getVolume() / 100.0) : 1.0; }
    void setVolume(double v) { if (m_engine) m_engine->setVolume(static_cast<int>(v * 100.0)); }
    qlonglong position() const { return m_engine ? static_cast<qlonglong>(m_engine->getCurrentTime() * 1000000.0) : 0; }
    double minimumRate() const { return 0.2; }
    double maximumRate() const { return 3.0; }
    bool canGoNext() const { return true; }
    bool canGoPrevious() const { return true; }
    bool canPlay() const { return true; }
    bool canPause() const { return true; }
    bool canSeek() const { return true; }
    bool canControl() const { return true; }

    QVariantMap metadata() const {
        QVariantMap map;
        map.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath("/org/mpris/MediaPlayer2/Track/Current")));
        if (m_engine) {
            auto info = m_engine->getDetailedMediaInfo();
            QString title = QString::fromStdString(info.mediaTitle);
            if (title.isEmpty() && !info.filePath.empty()) {
                title = QFileInfo(QString::fromStdString(info.filePath)).completeBaseName();
            }
            if (!title.isEmpty()) map.insert(QStringLiteral("xesam:title"), title);
            if (!info.filePath.empty()) map.insert(QStringLiteral("xesam:url"), QString::fromStdString(info.filePath));
            double dur = m_engine->getDuration();
            if (dur > 0.0) map.insert(QStringLiteral("mpris:length"), static_cast<qlonglong>(dur * 1000000.0));
        }
        return map;
    }

public slots:
    void Next() { if (m_ctrl) m_ctrl->Next(); }
    void Previous() { if (m_ctrl) m_ctrl->Previous(); }
    void Pause() { if (m_ctrl) m_ctrl->Pause(); }
    void PlayPause() { if (m_ctrl) m_ctrl->PlayPause(); }
    void Stop() { if (m_ctrl) m_ctrl->Stop(); }
    void Play() { if (m_ctrl) m_ctrl->Play(); }
    void Seek(qlonglong offsetUs) { if (m_ctrl) m_ctrl->Seek(offsetUs); }
    void SetPosition(const QDBusObjectPath& trackId, qlonglong positionUs) {
        if (m_ctrl) m_ctrl->SetPosition(trackId.path(), positionUs);
    }
    void OpenUri(const QString& uri) { if (m_ctrl) m_ctrl->OpenUri(uri); }

private:
    MprisController* m_ctrl = nullptr;
    IPlaybackEngine* m_engine = nullptr;
    PlaylistController* m_playlist = nullptr;
};
#endif

MprisController::MprisController(IPlaybackEngine* engine,
                                 PlaylistController* playlist,
                                 QWidget* mainWindow,
                                 QObject* parent)
    : QObject(parent), m_engine(engine), m_playlist(playlist), m_mainWindow(mainWindow) {
#if defined(__linux__) && defined(HAVE_QT_DBUS)
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        m_rootAdaptor = new MprisRootAdaptor(this);
        m_playerAdaptor = new MprisPlayerAdaptor(this, m_engine, m_playlist);
        if (bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this)) {
            m_registered = bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.jonakiplayer"));
            if (!m_registered) {
                m_registered = bus.registerService(
                    QStringLiteral("org.mpris.MediaPlayer2.jonakiplayer.instance%1")
                        .arg(QCoreApplication::applicationPid()));
            }
        }
    }
#endif
}

MprisController::~MprisController() {
#if defined(__linux__) && defined(HAVE_QT_DBUS)
    if (m_registered) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            bus.unregisterService(QStringLiteral("org.mpris.MediaPlayer2.jonakiplayer"));
            bus.unregisterObject(QStringLiteral("/org/mpris/MediaPlayer2"));
        }
    }
#endif
}

void MprisController::notifyPlaybackStateChanged() {
#if defined(__linux__) && defined(HAVE_QT_DBUS)
    if (!m_registered || !m_playerAdaptor) return;
    QDBusMessage sig = QDBusMessage::createSignal(
        QStringLiteral("/org/mpris/MediaPlayer2"),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    QVariantMap changed;
    changed.insert(QStringLiteral("PlaybackStatus"), static_cast<MprisPlayerAdaptor*>(m_playerAdaptor)->playbackStatus());
    sig << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
    QDBusConnection::sessionBus().send(sig);
#endif
}

void MprisController::notifyMetadataChanged() {
#if defined(__linux__) && defined(HAVE_QT_DBUS)
    if (!m_registered || !m_playerAdaptor) return;
    QDBusMessage sig = QDBusMessage::createSignal(
        QStringLiteral("/org/mpris/MediaPlayer2"),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    QVariantMap changed;
    changed.insert(QStringLiteral("Metadata"), static_cast<MprisPlayerAdaptor*>(m_playerAdaptor)->metadata());
    sig << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
    QDBusConnection::sessionBus().send(sig);
#endif
}

void MprisController::Raise() {
    PlatformWindowHelper::bringToFront(m_mainWindow);
}

void MprisController::Quit() {
    if (m_mainWindow) m_mainWindow->close();
    else QCoreApplication::quit();
}

void MprisController::Next() {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_playlist) m_playlist->playNext();
}

void MprisController::Previous() {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_playlist) m_playlist->playPrevious();
}

void MprisController::Pause() {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_engine) m_engine->pause();
}

void MprisController::PlayPause() {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_engine) m_engine->togglePlayPause();
}

void MprisController::Stop() {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_engine) m_engine->stop();
}

void MprisController::Play() {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_engine) m_engine->play();
}

void MprisController::Seek(qlonglong offsetUs) {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_engine) m_engine->seekRelative(static_cast<double>(offsetUs) / 1000000.0);
}

void MprisController::SetPosition(const QString&, qlonglong positionUs) {
    if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) return;
    if (m_engine && positionUs >= 0) m_engine->seek(static_cast<double>(positionUs) / 1000000.0, true);
}

void MprisController::OpenUri(const QString& uri) {
    if (uri.isEmpty()) return;
    if (m_playlist) {
        m_playlist->addPath(uri);
        if (m_playlist->model()->rowCount() > 0) {
            m_playlist->playIndex(m_playlist->model()->rowCount() - 1);
        }
    } else if (m_engine) {
        m_engine->loadMedia(uri.toStdString());
    }
}

} // namespace Jonaki

#if defined(__linux__) && defined(HAVE_QT_DBUS)
#include "MprisController.moc"
#endif
