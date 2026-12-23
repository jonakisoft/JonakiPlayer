#pragma once

#include "IPlaybackEngine.h"
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>

#if defined(HAVE_MPV)
#include <mpv/client.h>
#include <mpv/render_gl.h>
#endif

namespace Jonaki {

/**
 * @brief Concrete implementation of IPlaybackEngine using libmpv.
 *
 * Implements full asynchronous event loop handling, hardware decoding configuration,
 * property observation, and track introspection via libmpv C API.
 */
class MpvPlaybackEngine : public IPlaybackEngine {
public:
    MpvPlaybackEngine();
    ~MpvPlaybackEngine() override;

    // --- Lifecycle ---
    void setEmbeddedVideoOutput(bool embedded) { m_embeddedVideoOutput = embedded; }
    bool initialize() override;
    void shutdown() override;
    bool isInitialized() const override;

    // --- Media Controls ---
    bool loadMedia(const std::string& pathOrUrl) override;
    void play() override;
    void pause() override;
    void togglePlayPause() override;
    void stop() override;

    // --- Seeking & Timing ---
    void seek(double seconds, bool exact = false) override;
    void seekRelative(double seconds) override;
    void seekRelativeWithMode(double seconds, bool keyframe) override;
    void stepFrame(int direction) override;
    double getCurrentTime() const override;
    double getDuration() const override;
    PlaybackState getState() const override;

    // --- Speed & Volume ---
    void setSpeed(double speed) override;
    double getSpeed() const override;
    void setVolume(int volume) override;
    int getVolume() const override;
    void setMute(bool mute) override;
    bool isMute() const override;

    // --- Tracks ---
    std::vector<TrackInfo> getTracks() const override;
    bool selectTrack(const std::string& type, int trackId) override;
    bool selectSecondarySubtitle(int trackId) override;
    int getSecondarySubtitleId() const override;
    void reloadSubtitles() override;
    void loadExternalAudio(const std::string& audioPath) override;

    // --- Chapters, Buffering & Detailed Info ---
    std::vector<ChapterInfo> getChapters() const override;
    int getCurrentChapter() const override;
    void jumpToChapter(int index) override;
    double getBufferedDuration() const override;
    MediaDetailedInfo getDetailedMediaInfo() const override;

    // --- Subtitles & Audio Delay ---
    void setSubtitleDelay(double seconds) override;
    double getSubtitleDelay() const override;
    void loadExternalSubtitle(const std::string& subPath) override;
    void addExternalSubtitle(const std::string& subPath) override;
    void setSubtitleVisibility(bool visible) override;
    bool isSubtitleVisible() const override;
    std::string getCurrentSubtitleText() const override;

    // --- On-Screen Display (OSD) ---
    void showOsdMessage(const std::string& text, int durationMs = -1) override;
    void setDefaultOsdDurationMs(int durationMs) override;
    void setOsdColors(const std::string& osdColor, const std::string& osdBorderColor) override;
    void configureOsdStyle(const std::string& fontName, int fontSize) override;
    void setAudioDelay(double seconds) override;
    double getAudioDelay() const override;

    // --- Equalizer ---
    void setEqualizerBand(int bandIndex, double gainDb) override;
    double getEqualizerBand(int bandIndex) const override;
    void setEqualizerEnabled(bool enabled) override;
    bool isEqualizerEnabled() const override;
    void resetEqualizer() override;

    // --- Dynamic Audio Normalization ---
    void setAudioNormalization(bool enabled) override;
    bool isAudioNormalizationEnabled() const override;

    // --- Video Controls ---
    void setDeinterlacing(const std::string& mode) override;
    std::string getDeinterlacing() const override;
    void setAspectRatio(const std::string& ratio) override;
    std::string getAspectRatio() const override;
    void setVideoColor(int brightness, int contrast, int saturation, int hue) override;
    int getVideoBrightness() const override;
    int getVideoContrast() const override;
    int getVideoSaturation() const override;
    int getVideoHue() const override;
    void setVideoZoom(double logZoom) override;
    double getVideoZoom() const override;
    void setVideoPan(double panX, double panY) override;
    double getVideoPanX() const override;
    double getVideoPanY() const override;
    void resetVideoZoomAndPan() override;
    void setVideoFillMode(bool fill) override;
    bool isVideoFillMode() const override;
    bool getVideoDimensions(int& width, int& height) const override;
    bool getVideoDisplayDimensions(int& width, int& height) const override;
    void setVideoRotation(int degrees) override;
    int getVideoRotation() const override;
    void setAutoRotate(bool enabled) override;
    void setColorRange(const std::string& range) override;
    void setVideoResizeMethod(const std::string& method) override;
    void setDemuxer(const std::string& demuxer) override;
    void setAudioDecoderProfile(const std::string& profile) override;
    void setSubtitleLanguagePriority(const std::string& langs) override;
    void setNetworkCacheKb(int kb) override;
    void setDecoderThreads(int threads) override;
    void setPreventScreenSaver(bool prevent) override;
    void setSubtitleStyle(const std::string& fontName, int fontSize, const std::string& fontColor, int borderSize) override;
    void setSubtitleStyleExtended(bool bold, bool italic, bool opaqueBox, int shadowOffset, bool renderInMargins) override;
    void setSubtitleMargin(int verticalPercent) override;
    void setSubtitleSpacing(int spacing) override;
    int getSubtitleSpacing() const override;
    void setSubtitleAlignment(const std::string& alignX) override;
    void setSecondarySubtitlePos(int verticalPercent) override;
    void setSubtitleCodepage(const std::string& codepage) override;
    void setSubtitleAssOverride(const std::string& mode) override;
    void setSubtitleBottomMarginRatio(double ratio) override;
    double getSubtitleBottomMarginRatio() const override;
    void setKeepSyncAcrossFiles(bool keepAudio, bool keepSub) override;
    void setExtendCropPreset(const std::string& preset) override;
    std::string getExtendCropPreset() const override;
    void setStereo3DMode(const std::string& mode) override;
    std::string getStereo3DMode() const override;
    void setStereo3DSwapLeftRight(bool swap) override;
    bool isStereo3DSwapLeftRight() const override;
    void setHdrToneMapping(const std::string& algo, int targetPeak, bool iccAuto) override;
    void setDeinterlaceMethod(const std::string& method) override;
    void setVideoScaler(const std::string& scaler) override;
    void setOutputColorSpace(const std::string& colorspace) override;
    void setVideoEffects(const VideoEffects& fx) override;
    VideoEffects getVideoEffects() const override;
    void setAudioPreampDb(double db) override;
    double getAudioPreampDb() const override;
    void setAudioBalance(double balance) override;
    double getAudioBalance() const override;
    void setAudioPitchCorrection(bool enabled) override;
    bool isAudioPitchCorrectionEnabled() const override;
    void setAudioOutputSampleRate(int hz) override;
    int getAudioOutputSampleRate() const override;
    void setNormalizerParams(double targetPeak, int maxGainDb) override;
    void setAudioNormalizationMethod(const std::string& method) override;
    std::string getAudioNormalizationMethod() const override;
    void setAudioMeteringEnabled(bool enabled) override;
    double getAudioLevelNormalized() const override;
    void setCustomExtendCrop(int top, int bottom, int left, int right, bool extendMode) override;
    void getCustomExtendCrop(int& top, int& bottom, int& left, int& right, bool& extendMode) const override;
    void setVr360Enabled(bool enabled) override;
    bool isVr360Enabled() const override;
    void setVr360View(double yawDeg, double pitchDeg, double fovDeg) override;
    void getVr360View(double& yawDeg, double& pitchDeg, double& fovDeg) const override;

    // --- Audio Output Routing & Passthrough ---
    std::vector<AudioDeviceInfo> getAudioDevices() const override;
    void setAudioDevice(const std::string& deviceName) override;
    std::string getAudioDevice() const override;
    void setSpeakerChannels(const std::string& channels, bool expandStereo) override;
    void setAudioPassthrough(bool enabled) override;
    void setAudioEffects(const AudioEffects& fx) override;
    AudioEffects getAudioEffects() const override;
    std::string getActiveAudioFilterString() const override;
    std::string getActiveVideoFilterString() const override;

    // --- HTTP Headers, Video Transforms, Shaders & Recording ---
    void setHttpOptions(const std::string& userAgent, const std::string& referer, const std::string& headers) override;
    void setVideoFlip(bool horizontal, bool vertical) override;
    bool isVideoFlipHorizontal() const override;
    bool isVideoFlipVertical() const override;
    void setVideoStretch(double scaleX, double scaleY) override;
    double getVideoScaleX() const override;
    double getVideoScaleY() const override;
    void setGlslShaders(const std::vector<std::string>& shaderPaths) override;
    std::vector<std::string> getGlslShaders() const override;
    void setGlslShaderStacks(const std::vector<std::string>& preResize, const std::vector<std::string>& postResize) override;
    std::vector<std::string> getPreResizeShaders() const override;
    std::vector<std::string> getPostResizeShaders() const override;
    bool startRecording(const std::string& outputPath) override;
    bool startAudioRecording(const std::string& outputPath) override;
    void stopRecording() override;
    bool isRecording() const override;
    bool isAudioOnlyRecording() const override;
    // --- Hardware Decoding Introspection & Configuration ---
    void setHwdecProfile(const std::string& profile) override;
    std::string getRequestedHwdecProfile() const override;
    std::string getActiveHwdecDecoder() const override;
    std::string getHwdecActive() const override;
    std::string getVideoCodec() const override;

    // --- A-B Repeat Loop ---
    void setLoopPointA(double seconds) override;
    void setLoopPointB(double seconds) override;
    void clearLoopPointA() override;
    void clearLoopPointB() override;
    void clearLoop() override;
    double getLoopPointA() const override;
    double getLoopPointB() const override;
    bool isLoopActive() const override;
    void toggleLoop() override;
    void setLoopRepeatCount(int count) override;
    int getLoopRepeatCount() const override;
    int getLoopCompletedCount() const override;
    void setLoopRange(double startSec, double endSec, int repeatCount = 0) override;
    void shiftLoopRange(double deltaSec) override;

    // --- TLS / HTTPS Security ---
    void setTlsCaFile(const std::string& path) override;
    std::string getTlsCaFile() const override;

    // --- Frame Capture ---
    bool captureFrame(const std::string& outputPath, CaptureMode mode = CaptureMode::Subtitles) override;
    bool captureFrameAsync(const std::string& outputPath, CaptureMode mode = CaptureMode::Subtitles, CaptureCallback callback = nullptr) override;
    void cancelPendingCaptures() override;

    // --- Performance Telemetry & Diagnostics ---
    PlaybackTelemetry getTelemetry() const override;

    // --- Callbacks ---
    void setOnStateChanged(StateChangedCallback cb) override;
    void addOnStateChanged(StateChangedCallback cb) override;
    void setOnTimeChanged(TimeChangedCallback cb) override;
    void addOnTimeChanged(TimeChangedCallback cb) override;
    void setOnTrackListChanged(TrackListChangedCallback cb) override;
    void setOnError(ErrorCallback cb) override;
    void addOnEndOfFile(EndOfFileCallback cb) override;
    void clearOnEndOfFile() override;
    void setOnChaptersChanged(ChaptersChangedCallback cb) override;

    // Direct access to underlying mpv_handle for rendering contexts
#if defined(HAVE_MPV)
    mpv_handle* rawHandle() const { return m_mpv; }
#endif

private:
    void eventLoopWorker();
    void handleMpvEvent(void* eventPtr);
    void updateTracks();
    void updateChapters();
    void applyAudioFilters();
    void applyVideoFilters();
    void notifyStateChanged(PlaybackState state);
    void notifyTimeChanged(double currentTime, double duration);
    void notifyError(PlaybackError error, const std::string& message);
    void notifyEndOfFile();
    void updateScreenSaverInhibit(PlaybackState state);

#if defined(HAVE_MPV)
    mpv_handle* m_mpv = nullptr;
#endif

    std::atomic<bool> m_initialized{false};
    bool m_embeddedVideoOutput{false};
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_shuttingDown{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_eventThreadFinished{false};
    std::thread m_eventThread;
    mutable std::mutex m_workerMutex;
    std::condition_variable m_workerCv;

    static constexpr uint64_t CMD_REPLY_SHUTDOWN_STOP = 0x53544F50; // "STOP"
    static constexpr uint64_t PROP_REPLY_TAG_MASK = 0xF000000000000000ULL;
    static constexpr uint64_t PROP_REPLY_SEQ_MASK = ~PROP_REPLY_TAG_MASK;
    static constexpr uint64_t PROP_REPLY_VOLUME   = 0x1000000000000000ULL;
    static constexpr uint64_t PROP_REPLY_MUTE     = 0x2000000000000000ULL;
    static constexpr uint64_t PROP_REPLY_SPEED    = 0x3000000000000000ULL;

    struct AsyncPropSync {
        uint64_t writeSeq = 0;
        uint64_t ackedSeq = 0;
    };
    void submitAsyncObservedPropertyLocked(AsyncPropSync& sync, uint64_t tag, const char* propName, int format, void* data);

    std::atomic<bool> m_shutdownStopAcknowledged{false};
    mutable std::mutex m_shutdownStopMutex;
    std::condition_variable m_shutdownStopCv;

    mutable std::mutex m_stateMutex;
    PlaybackState m_state{PlaybackState::Stopped};
    double m_currentTime = 0.0;
    double m_duration = 0.0;
    double m_speed = 1.0;
    int m_volume = 100;
    bool m_mute = false;
    AsyncPropSync m_speedSync;
    AsyncPropSync m_volumeSync;
    AsyncPropSync m_muteSync;
    double m_subDelay = 0.0;
    bool m_subVisibility = true;
    double m_audioDelay = 0.0;
    bool m_equalizerEnabled = false;
    std::vector<double> m_equalizerBands = std::vector<double>(10, 0.0);
    bool m_audioNormalizationEnabled = false;
    double m_normTargetPeak = 0.95;
    int m_normMaxGainDb = 10;
    std::string m_deinterlaceMode = "off";
    std::string m_deinterlaceMethod = "Auto (Default)";
    std::string m_aspectRatio = "default";
    int m_videoRotation = 0;
    int m_brightness = 0;
    int m_contrast = 0;
    int m_saturation = 0;
    int m_hue = 0;
    double m_videoZoom = 0.0;
    double m_videoPanX = 0.0;
    double m_videoPanY = 0.0;
    bool m_videoFillMode = false;
    bool m_eofNotified = false;
    bool m_preventScreenSaver = true;
    std::string m_requestedHwdec = "auto-safe";
    mutable std::string m_hwdecActive = "no";
    mutable std::string m_videoCodec;
    std::string m_currentMediaUri;
    std::string m_tlsCaFile;
    double m_loopA = -1.0;
    double m_loopB = -1.0;
    bool m_loopActive = false;
    int m_loopMaxCount = 0; // 0 = infinite
    int m_loopCompletedCount = 0;
    double m_lastLoopObservedSec = -1.0;
    std::vector<TrackInfo> m_tracks;
    std::vector<ChapterInfo> m_chapters;
    int m_currentChapter = -1;
    double m_bufferedDuration = 0.0;
    int m_secondarySubId = -1;
    std::string m_audioDevice = "auto";
    bool m_flipH = false;
    bool m_flipV = false;
    double m_videoScaleX = 1.0;
    double m_videoScaleY = 1.0;
    std::vector<std::string> m_glslShaders;
    std::vector<std::string> m_preResizeShaders;
    std::vector<std::string> m_postResizeShaders;
    bool m_recording = false;
    bool m_audioOnlyRecording = false;
    bool m_httpOptionsArmed = false;
    bool m_keepAudioDelay = false;
    bool m_keepSubDelay = false;
    bool m_fileLoaded = false;
    double m_pendingSeekSec = -1.0;
    bool m_pendingSeekExact = true;
    std::vector<std::string> m_pendingExternalSubs;
    std::vector<std::string> m_pendingExternalAudios;
    int m_defaultOsdDurationMs = 1500;
    std::string m_speakerChannels = "Stereo (2.0 channels)";
    bool m_expandStereo = false;
    AudioEffects m_audioEffects;
    double m_audioPreampDb = 0.0;
    double m_audioBalance = 0.0;
    bool m_audioPitchCorrection = true;
    int m_audioSampleRate = 0;
    double m_subBottomMarginRatio = 0.0;
    int m_subSpacing = 0;
    std::string m_extendCropPreset = "Off";
    int m_cropTop = 0;
    int m_cropBottom = 0;
    int m_cropLeft = 0;
    int m_cropRight = 0;
    bool m_cropExtendMode = false;
    bool m_vr360Enabled = false;
    double m_vrYawDeg = 0.0;
    double m_vrPitchDeg = 0.0;
    double m_vrFovDeg = 90.0;
    std::string m_normMethod = "dynaudnorm";
    bool m_audioMeteringEnabled = false;
    std::string m_stereo3DMode = "Off";
    bool m_stereo3DSwap = false;
    VideoEffects m_videoEffects;
    std::string m_activeAudioFilter;
    std::string m_activeVideoFilter;

    struct PendingCapture {
        uint64_t id{0};
        std::string outputPath;
        CaptureMode mode{CaptureMode::Subtitles};
        CaptureCallback callback;
    };
    std::atomic<uint64_t> m_captureSeq{0};
    mutable std::mutex m_captureMutex;
    std::unordered_map<uint64_t, PendingCapture> m_pendingCaptures;

    mutable std::mutex m_callbackMutex;
    std::vector<StateChangedCallback> m_stateChangedListeners;
    std::vector<TimeChangedCallback> m_timeChangedListeners;
    std::vector<EndOfFileCallback> m_endOfFileListeners;
    TrackListChangedCallback m_onTrackListChanged;
    ErrorCallback m_onError;
    ChaptersChangedCallback m_onChaptersChanged;
};

} // namespace Jonaki
