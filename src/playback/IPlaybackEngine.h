#pragma once

#include <string>
#include <vector>
#include <functional>
#include <cstdint>

namespace Jonaki {

/**
 * @brief Represents the playback state of the media engine.
 */
enum class PlaybackState {
    Stopped,
    Playing,
    Paused
};

/**
 * @brief Detailed information about an elementary media stream.
 */
struct TrackInfo {
    int id = -1;
    std::string type;     // "video", "audio", "sub"
    std::string title;
    std::string language;
    std::string codec;
    bool selected = false;
    bool external = false;
};

struct ChapterInfo {
    int index = 0;
    std::string title;
    double timeSec = 0.0;
};

struct AudioDeviceInfo {
    std::string name;
    std::string description;
};

struct AudioEffects {
    bool crystal = false;
    bool noiseReduction = false;
    bool echo = false;
    bool voiceRemoval = false;
    bool voiceEmphasis = false;
    bool swapStereo = false;
    int channelMode = 0; // 0=Stereo/Both, 1=Left Only, 2=Right Only
};

struct VideoEffects {
    bool soften = false;
    bool sharpen = false;
    bool deblock = false;
    bool denoise3d = false;
    bool gradualDenoise = false;
    bool deband = false;
    bool motionBlur = false;
    bool autoLevels = false;
};

struct MediaDetailedInfo {
    std::string filePath;
    std::string fileFormat;
    int64_t fileSizeBytes = 0;
    std::string mediaTitle;
    std::string demuxer;
    std::string videoCodec;
    int videoWidth = 0;
    int videoHeight = 0;
    double fps = 0.0;
    std::string pixelFormat;
    std::string colorPrimaries;
    std::string colorGamma;
    std::string colorMatrix;
    double hdrSigPeak = 0.0;
    int64_t videoBitrate = 0;
    std::string hwdecCurrent;
    std::string audioCodec;
    int audioSampleRate = 0;
    int audioChannels = 0;
    std::string audioChannelLayout;
    std::string audioFormat;
    int64_t audioBitrate = 0;
    std::vector<std::pair<std::string, std::string>> metadata;
};

/**
 * @brief Common playback error categories.
 */
enum class PlaybackError {
    None,
    FileNotFound,
    InvalidMedia,
    DecoderInitializationFailed,
    NetworkError,
    UnsupportedFormat,
    CorruptedMedia,
    PrematureEof,
    Unknown
};

/**
 * @brief Frame capture mode options for video screenshots.
 */
enum class CaptureMode {
    Video,      ///< Original video frame at native resolution without subtitle or OSD overlays
    Subtitles,  ///< Video frame with subtitle overlays rendered
    Window      ///< Rendered mpv video output with subtitles and OSD overlays
};

/**
 * @brief Real-time runtime telemetry snapshot for performance benchmarking and A/V sync analysis.
 */
struct PlaybackTelemetry {
    // A/V Sync (libmpv properties)
    bool avsyncValid{false};
    double avsync{0.0};                 // seconds (positive: audio leads video)
    bool totalAvsyncChangeValid{false};
    double totalAvsyncChange{0.0};      // cumulative A/V sync correction (seconds)
    bool audioPtsValid{false};
    double audioPts{0.0};               // presentation timestamp of audio (seconds)
    bool timePosValid{false};
    double timePos{0.0};                // presentation timestamp of video / playback position (seconds)
    double duration{0.0};               // container duration (seconds)

    // Frame Drops & Presentation Timing
    int64_t decoderDropFrameCount{0};   // "drop-frame-count"
    int64_t voDropFrameCount{0};        // "vo-drop-frame-count"
    int64_t mistimedFrameCount{0};      // "mistimed-frame-count"
    int64_t delayedFrameCount{0};       // "delayed-frame-count"

    // Stream & Hardware Decoder State
    std::string hwdecCurrent{"no"};     // "hwdec-current" ("no", "dxva2", etc.)
    std::string videoCodec;             // "video-codec"
    std::string audioCodec;             // "audio-codec"
    double estimatedVfFps{0.0};         // "estimated-vf-fps"
    double audioDelay{0.0};             // "audio-delay" (seconds)
};

/**
 * @brief Pure abstract playback engine interface.
 * 
 * This interface isolates all multimedia operations from specific engine
 * implementations (such as libmpv, GStreamer, or DirectShow), ensuring clean
 * decoupling and independent testability.
 */
class IPlaybackEngine {
public:
    virtual ~IPlaybackEngine() = default;

    // --- Lifecycle ---
    virtual bool initialize() = 0;
    virtual void shutdown() = 0;
    virtual bool isInitialized() const = 0;

    // --- Media Controls ---
    virtual bool loadMedia(const std::string& pathOrUrl) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void togglePlayPause() = 0;
    virtual void stop() = 0;

    // --- Seeking & Timing ---
    virtual void seek(double seconds, bool exact = false) = 0;
    virtual void seekRelative(double seconds) = 0;
    virtual void seekRelativeWithMode(double seconds, bool keyframe) {
        (void)keyframe;
        seekRelative(seconds);
    }
    virtual void stepFrame(int direction) = 0; // +1 forward, -1 backward
    virtual double getCurrentTime() const = 0;
    virtual double getDuration() const = 0;
    virtual PlaybackState getState() const = 0;

    // --- Speed & Audio Volume ---
    virtual void setSpeed(double speed) = 0;
    virtual double getSpeed() const = 0;
    virtual void setVolume(int volume) = 0; // 0 to 100 (or up to 200)
    virtual int getVolume() const = 0;
    virtual void setMute(bool mute) = 0;
    virtual bool isMute() const = 0;

    // --- Stream & Track Management ---
    virtual std::vector<TrackInfo> getTracks() const = 0;
    virtual bool selectTrack(const std::string& type, int trackId) = 0;
    virtual bool selectSecondarySubtitle(int trackId) { (void)trackId; return false; }
    virtual int getSecondarySubtitleId() const { return -1; }
    virtual void reloadSubtitles() {}
    virtual void loadExternalAudio(const std::string& audioPath) { (void)audioPath; }

    // --- Chapters, Buffering & Detailed Info ---
    virtual std::vector<ChapterInfo> getChapters() const { return {}; }
    virtual int getCurrentChapter() const { return -1; }
    virtual void jumpToChapter(int index) { (void)index; }
    virtual double getBufferedDuration() const { return 0.0; }
    virtual MediaDetailedInfo getDetailedMediaInfo() const { return {}; }

    // --- Subtitles ---
    virtual void setSubtitleDelay(double seconds) = 0;
    virtual double getSubtitleDelay() const = 0;
    virtual void loadExternalSubtitle(const std::string& subPath) = 0;
    virtual void addExternalSubtitle(const std::string& subPath) { loadExternalSubtitle(subPath); }
    virtual void setSubtitleVisibility(bool visible) = 0;
    virtual bool isSubtitleVisible() const = 0;
    virtual std::string getCurrentSubtitleText() const { return ""; }

    // --- On-Screen Display (OSD) ---
    virtual void showOsdMessage(const std::string& text, int durationMs = -1) = 0;
    virtual void setDefaultOsdDurationMs(int durationMs) { (void)durationMs; }
    virtual void setOsdColors(const std::string& osdColor, const std::string& osdBorderColor) {
        (void)osdColor;
        (void)osdBorderColor;
    }
    virtual void configureOsdStyle(const std::string& fontName, int fontSize) {
        (void)fontName;
        (void)fontSize;
    }

    // --- Audio Delay ---
    virtual void setAudioDelay(double seconds) = 0;
    virtual double getAudioDelay() const = 0;

    // --- Equalizer ---
    virtual void setEqualizerBand(int bandIndex, double gainDb) = 0; // bandIndex 0-9, gain -12dB to +12dB
    virtual double getEqualizerBand(int bandIndex) const = 0;
    virtual void setEqualizerEnabled(bool enabled) = 0;
    virtual bool isEqualizerEnabled() const = 0;
    virtual void resetEqualizer() = 0;

    // --- Dynamic Audio Normalization ---
    virtual void setAudioNormalization(bool enabled) = 0;
    virtual bool isAudioNormalizationEnabled() const = 0;

    // --- Video Deinterlacing ---
    virtual void setDeinterlacing(const std::string& mode) = 0; // "off", "on", "auto"
    virtual std::string getDeinterlacing() const = 0;

    // --- Video Aspect Ratio & Zoom ---
    virtual void setAspectRatio(const std::string& ratio) = 0; // e.g., "default", "16:9", "4:3"
    virtual std::string getAspectRatio() const = 0;

    // --- Video Color, Rotation, Zoom/Pan, Normalizer & Subtitle Styling ---
    virtual void setVideoColor(int brightness, int contrast, int saturation, int hue) {
        (void)brightness; (void)contrast; (void)saturation; (void)hue;
    }
    virtual int getVideoBrightness() const { return 0; }
    virtual int getVideoContrast() const { return 0; }
    virtual int getVideoSaturation() const { return 0; }
    virtual int getVideoHue() const { return 0; }
    virtual void setVideoZoom(double logZoom) { (void)logZoom; }
    virtual double getVideoZoom() const { return 0.0; }
    virtual void setVideoPan(double panX, double panY) { (void)panX; (void)panY; }
    virtual double getVideoPanX() const { return 0.0; }
    virtual double getVideoPanY() const { return 0.0; }
    virtual void resetVideoZoomAndPan() {}
    virtual void setVideoFillMode(bool fill) { (void)fill; }
    virtual bool isVideoFillMode() const { return false; }
    virtual bool getVideoDimensions(int& width, int& height) const {
        width = 0; height = 0; return false;
    }
    virtual bool getVideoDisplayDimensions(int& width, int& height) const {
        return getVideoDimensions(width, height);
    }
    virtual void setVideoRotation(int degrees) { (void)degrees; }
    virtual int getVideoRotation() const { return 0; }
    virtual void setAutoRotate(bool enabled) { (void)enabled; }
    virtual void setColorRange(const std::string& range) { (void)range; }
    virtual void setVideoResizeMethod(const std::string& method) { (void)method; }
    virtual void setDemuxer(const std::string& demuxer) { (void)demuxer; }
    virtual void setAudioDecoderProfile(const std::string& profile) { (void)profile; }
    virtual void setSubtitleLanguagePriority(const std::string& langs) { (void)langs; }
    virtual void setNetworkCacheKb(int kb) { (void)kb; }
    virtual void setDecoderThreads(int threads) { (void)threads; }
    virtual void setPreventScreenSaver(bool prevent) { (void)prevent; }
    virtual void setSubtitleStyle(const std::string& fontName, int fontSize, const std::string& fontColor, int borderSize) {
        (void)fontName; (void)fontSize; (void)fontColor; (void)borderSize;
    }
    virtual void setSubtitleStyleExtended(bool bold, bool italic, bool opaqueBox, int shadowOffset, bool renderInMargins) {
        (void)bold; (void)italic; (void)opaqueBox; (void)shadowOffset; (void)renderInMargins;
    }
    virtual void setSubtitleMargin(int verticalPercent) { (void)verticalPercent; }
    virtual void setSubtitleSpacing(int spacing) { (void)spacing; }
    virtual int getSubtitleSpacing() const { return 0; }
    virtual void setSubtitleAlignment(const std::string& alignX) { (void)alignX; }
    virtual void setSecondarySubtitlePos(int verticalPercent) { (void)verticalPercent; }
    virtual void setSubtitleCodepage(const std::string& codepage) { (void)codepage; }
    virtual void setSubtitleAssOverride(const std::string& mode) { (void)mode; }
    virtual void setSubtitleBottomMarginRatio(double ratio) { (void)ratio; }
    virtual double getSubtitleBottomMarginRatio() const { return 0.0; }
    virtual void setKeepSyncAcrossFiles(bool keepAudio, bool keepSub) { (void)keepAudio; (void)keepSub; }
    virtual void setExtendCropPreset(const std::string& preset) { (void)preset; }
    virtual std::string getExtendCropPreset() const { return "Off"; }
    virtual void setCustomExtendCrop(int top, int bottom, int left, int right, bool extendMode) {
        (void)top; (void)bottom; (void)left; (void)right; (void)extendMode;
    }
    virtual void getCustomExtendCrop(int& top, int& bottom, int& left, int& right, bool& extendMode) const {
        top = bottom = left = right = 0; extendMode = false;
    }
    virtual void setVr360Enabled(bool enabled) { (void)enabled; }
    virtual bool isVr360Enabled() const { return false; }
    virtual void setVr360View(double yawDeg, double pitchDeg, double fovDeg) {
        (void)yawDeg; (void)pitchDeg; (void)fovDeg;
    }
    virtual void getVr360View(double& yawDeg, double& pitchDeg, double& fovDeg) const {
        yawDeg = 0.0; pitchDeg = 0.0; fovDeg = 90.0;
    }
    virtual void setStereo3DMode(const std::string& mode) { (void)mode; }
    virtual std::string getStereo3DMode() const { return "Off"; }
    virtual void setStereo3DSwapLeftRight(bool swap) { (void)swap; }
    virtual bool isStereo3DSwapLeftRight() const { return false; }
    virtual void setHdrToneMapping(const std::string& algo, int targetPeak, bool iccAuto) {
        (void)algo; (void)targetPeak; (void)iccAuto;
    }
    virtual void setDeinterlaceMethod(const std::string& method) { (void)method; }
    virtual void setVideoScaler(const std::string& scaler) { (void)scaler; }
    virtual void setOutputColorSpace(const std::string& colorspace) { (void)colorspace; }
    virtual void setVideoEffects(const VideoEffects& fx) { (void)fx; }
    virtual VideoEffects getVideoEffects() const { return {}; }
    virtual void setAudioPreampDb(double db) { (void)db; }
    virtual double getAudioPreampDb() const { return 0.0; }
    virtual void setAudioBalance(double balance) { (void)balance; }
    virtual double getAudioBalance() const { return 0.0; }
    virtual void setAudioPitchCorrection(bool enabled) { (void)enabled; }
    virtual bool isAudioPitchCorrectionEnabled() const { return true; }
    virtual void setAudioOutputSampleRate(int hz) { (void)hz; }
    virtual int getAudioOutputSampleRate() const { return 0; }
    virtual void setNormalizerParams(double targetPeak, int maxGainDb) {
        (void)targetPeak; (void)maxGainDb;
    }
    virtual void setAudioNormalizationMethod(const std::string& method) { (void)method; }
    virtual std::string getAudioNormalizationMethod() const { return "dynaudnorm"; }
    virtual void setAudioMeteringEnabled(bool enabled) { (void)enabled; }
    virtual double getAudioLevelNormalized() const { return 0.0; }

    // --- Audio Output Routing & Passthrough ---
    virtual std::vector<AudioDeviceInfo> getAudioDevices() const { return {}; }
    virtual void setAudioDevice(const std::string& deviceName) { (void)deviceName; }
    virtual std::string getAudioDevice() const { return "auto"; }
    virtual void setSpeakerChannels(const std::string& channels, bool expandStereo) {
        (void)channels; (void)expandStereo;
    }
    virtual void setAudioPassthrough(bool enabled) { (void)enabled; }
    virtual void setAudioEffects(const AudioEffects& fx) { (void)fx; }
    virtual AudioEffects getAudioEffects() const { return {}; }
    virtual std::string getActiveAudioFilterString() const { return ""; }
    virtual std::string getActiveVideoFilterString() const { return ""; }

    // --- HTTP Headers, Video Transforms, Shaders & Recording ---
    virtual void setHttpOptions(const std::string& userAgent, const std::string& referer, const std::string& headers) {
        (void)userAgent; (void)referer; (void)headers;
    }
    virtual void setVideoFlip(bool horizontal, bool vertical) { (void)horizontal; (void)vertical; }
    virtual bool isVideoFlipHorizontal() const { return false; }
    virtual bool isVideoFlipVertical() const { return false; }
    virtual void setVideoStretch(double scaleX, double scaleY) { (void)scaleX; (void)scaleY; }
    virtual double getVideoScaleX() const { return 1.0; }
    virtual double getVideoScaleY() const { return 1.0; }
    virtual void setGlslShaders(const std::vector<std::string>& shaderPaths) { (void)shaderPaths; }
    virtual std::vector<std::string> getGlslShaders() const { return {}; }
    virtual void setGlslShaderStacks(const std::vector<std::string>& preResize, const std::vector<std::string>& postResize) {
        std::vector<std::string> merged = preResize;
        merged.insert(merged.end(), postResize.begin(), postResize.end());
        setGlslShaders(merged);
    }
    virtual std::vector<std::string> getPreResizeShaders() const { return {}; }
    virtual std::vector<std::string> getPostResizeShaders() const { return getGlslShaders(); }
    virtual bool startRecording(const std::string& outputPath) { (void)outputPath; return false; }
    virtual bool startAudioRecording(const std::string& outputPath) { return startRecording(outputPath); }
    virtual void stopRecording() {}
    virtual bool isRecording() const { return false; }
    virtual bool isAudioOnlyRecording() const { return false; }

    // --- Hardware Decoding Introspection & Configuration ---
    virtual void setHwdecProfile(const std::string& profile) = 0; // "auto-safe", "d3d11va", "d3d11va-copy", "dxva2", "dxva2-copy", "no"
    virtual std::string getRequestedHwdecProfile() const = 0;
    virtual std::string getActiveHwdecDecoder() const = 0;
    virtual std::string getHwdecActive() const = 0;
    virtual std::string getVideoCodec() const = 0;

    // --- A-B Repeat Loop ---
    virtual void setLoopPointA(double seconds) = 0;
    virtual void setLoopPointB(double seconds) = 0;
    virtual void clearLoopPointA() = 0;
    virtual void clearLoopPointB() = 0;
    virtual void clearLoop() = 0;
    virtual double getLoopPointA() const = 0; // -1.0 if unset
    virtual double getLoopPointB() const = 0; // -1.0 if unset
    virtual bool isLoopActive() const = 0;
    virtual void toggleLoop() = 0;
    virtual void setLoopRepeatCount(int count) { (void)count; }
    virtual int getLoopRepeatCount() const { return 0; }
    virtual int getLoopCompletedCount() const { return 0; }
    virtual void setLoopRange(double startSec, double endSec, int repeatCount = 0) {
        setLoopPointA(startSec);
        setLoopPointB(endSec);
        setLoopRepeatCount(repeatCount);
    }
    virtual void shiftLoopRange(double deltaSec) { (void)deltaSec; }

    // --- TLS / HTTPS Security ---
    virtual void setTlsCaFile(const std::string& path) { (void)path; }
    virtual std::string getTlsCaFile() const { return ""; }

    // --- Frame Capture ---
    using CaptureCallback = std::function<void(bool success, const std::string& message)>;
    virtual bool captureFrame(const std::string& outputPath, CaptureMode mode = CaptureMode::Subtitles) = 0;
    virtual bool captureFrameAsync(const std::string& outputPath, CaptureMode mode = CaptureMode::Subtitles, CaptureCallback callback = nullptr) = 0;
    virtual void cancelPendingCaptures() = 0;

    // --- Performance Telemetry & Diagnostics ---
    virtual PlaybackTelemetry getTelemetry() const = 0;

    // --- Callbacks & Observers ---
    using StateChangedCallback = std::function<void(PlaybackState)>;
    using TimeChangedCallback = std::function<void(double currentTime, double duration)>;
    using TrackListChangedCallback = std::function<void(const std::vector<TrackInfo>&)>;
    using ErrorCallback = std::function<void(PlaybackError error, const std::string& message)>;
    using EndOfFileCallback = std::function<void()>;
    using ChaptersChangedCallback = std::function<void(const std::vector<ChapterInfo>&)>;

    virtual void setOnStateChanged(StateChangedCallback cb) = 0;
    virtual void addOnStateChanged(StateChangedCallback cb) { setOnStateChanged(std::move(cb)); }
    virtual void setOnTimeChanged(TimeChangedCallback cb) = 0;
    virtual void addOnTimeChanged(TimeChangedCallback cb) { setOnTimeChanged(std::move(cb)); }
    virtual void setOnTrackListChanged(TrackListChangedCallback cb) = 0;
    virtual void setOnError(ErrorCallback cb) = 0;
    virtual void addOnEndOfFile(EndOfFileCallback cb) { (void)cb; }
    virtual void clearOnEndOfFile() {}
    virtual void setOnChaptersChanged(ChaptersChangedCallback cb) { (void)cb; }
};

} // namespace Jonaki
