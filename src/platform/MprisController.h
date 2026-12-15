#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

namespace Jonaki {

class IPlaybackEngine;
class PlaylistController;

/**
 * @brief Linux MPRIS2 D-Bus media integration (org.mpris.MediaPlayer2).
 * Provides desktop media key and tray/panel control on Wayland/X11 when built with Qt6::DBus;
 * safely acts as a lightweight no-op on platforms without D-Bus.
 */
class MprisController : public QObject {
    Q_OBJECT

public:
    explicit MprisController(IPlaybackEngine* engine,
                             PlaylistController* playlist,
                             QWidget* mainWindow = nullptr,
                             QObject* parent = nullptr);
    ~MprisController() override;

    bool isRegistered() const { return m_registered; }
    void notifyPlaybackStateChanged();
    void notifyMetadataChanged();

public slots:
    // Root org.mpris.MediaPlayer2 methods
    void Raise();
    void Quit();

    // Player org.mpris.MediaPlayer2.Player methods
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong offsetUs);
    void SetPosition(const QString& trackId, qlonglong positionUs);
    void OpenUri(const QString& uri);

private:
    IPlaybackEngine* m_engine = nullptr;
    PlaylistController* m_playlist = nullptr;
    QWidget* m_mainWindow = nullptr;
    bool m_registered = false;
    QObject* m_rootAdaptor = nullptr;
    QObject* m_playerAdaptor = nullptr;
};

} // namespace Jonaki
