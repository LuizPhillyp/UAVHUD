#pragma once

#include "video/video.h"
#include "telemetry/telemetry.h"
#include <QSettings>
#include <QStringList>
#include <QVariantMap>
#include <functional>
#include <memory>
#include <vector>
#include <utility>

class Configuration : public QObject{

    private:
        Q_OBJECT

        Q_PROPERTY(QStringList videoDevices READ getVideoDevices NOTIFY videoDevicesChanged)

        Q_PROPERTY(int selectedVideoDevice READ getSelectedVideoDevice NOTIFY selectedVideoDeviceChanged)

        Q_PROPERTY(bool networkVideoSelected READ isNetworkVideoSelected NOTIFY selectedVideoDeviceChanged)

        Q_PROPERTY(QString videoStatus READ getVideoStatus NOTIFY videoStatusChanged)

        Q_PROPERTY(QStringList videoFormats READ getVideoFormats NOTIFY videoModesChanged)
        Q_PROPERTY(QStringList videoResolutions READ getVideoResolutions NOTIFY videoModesChanged)
        Q_PROPERTY(QStringList videoFrameRates READ getVideoFrameRates NOTIFY videoModesChanged)
        Q_PROPERTY(int selectedVideoFormat READ getSelectedVideoFormat NOTIFY videoModesChanged)
        Q_PROPERTY(int selectedVideoResolution READ getSelectedVideoResolution NOTIFY videoModesChanged)
        Q_PROPERTY(int selectedVideoFrameRate READ getSelectedVideoFrameRate NOTIFY videoModesChanged)

        Q_PROPERTY(QString telemetryStatus READ getTelemetryStatus NOTIFY telemetryStatusChanged)
        Q_PROPERTY(bool telemetryRunning READ isTelemetryRunning NOTIFY telemetryStatusChanged)
        Q_PROPERTY(bool telemetryBusy READ isTelemetryBusy NOTIFY telemetryStatusChanged)

        VideoReceiver& receiver;
        TelemetryReceiver& telemetryReceiver;

        QSettings connectionSettings{"UAVHUD", "UAVHUD"};
        QVariantMap savedVideo = connectionSettings.value("connections/video").toMap();
        QVariantMap savedTelemetry = connectionSettings.value("connections/telemetry").toMap();
        QVariantMap pendingTelemetry;
        QString pendingRTSPUrl;

        void rememberConnection(const QString& key, QVariantMap& saved, const QVariantMap& candidate);

        void rememberTelemetry(TelemetryStatus status);
        TelemetryStatus telemetryStatus = TelemetryStatus::Inactive;
        bool telemetryBusy = false;

        bool requestTelemetry(std::function<void(TelemetryReceiver&)> operation);

        std::vector<VideoDevice> devices;

        int selectedVideoDevice = -1;
        bool networkVideoSelected = false;

        ReceiverStatus videoStatus = ReceiverStatus::Inactive;

        using Caps = std::shared_ptr<GstCaps>;

        struct VideoOption{

            QString label;
            Caps caps;

        };

        std::vector<VideoOption> formats;
        std::vector<VideoOption> resolutions;
        std::vector<VideoOption> frameRates;

        int selectedVideoFormat = -1;
        int selectedVideoResolution = -1;
        int selectedVideoFrameRate = -1;

        Caps negotiatedCaps;
        Caps negotiatedDecodedCaps;

        static Caps ownCaps(GstCaps* caps);

        static QStringList labels(const std::vector<VideoOption>& options);

        static Caps formatCaps(const GstStructure* structure);

        static QString formatLabel(const GstStructure* structure);

        static Caps resolutionCaps(const Caps& format, int width, int height);

        static Caps frameRateCaps(const Caps& resolution, int numerator, int denominator);

        static int addOption(std::vector<VideoOption>& options, const QString& label, const Caps& caps);

        static QString resolutionLabel(int width, int height);

        static QString frameRateLabel(int numerator, int denominator);

        static std::vector<int> integerChoices(const GValue* value);

        static std::vector<std::pair<int, int>> fractionChoices(const GValue* value);

        bool hasSelectedDevice() const;

        void clearVideoModes();

        void updateNetworkVideoModes();

        void updateVideoModes();

        void selectVideoMode(const std::vector<VideoOption>& options, int index, int selected);

    public:
        Configuration(VideoReceiver& receiver, TelemetryReceiver& telemetryReceiver);

        Q_INVOKABLE QVariantMap lastVideoConnection() const{

            return savedVideo;

        }
        Q_INVOKABLE QVariantMap lastTelemetryConnection() const{

            return savedTelemetry;

        }

        void restoreLocalVideoSelection();

        void connectSavedSources();

        void saveConnectionState();

        QString getTelemetryStatus() const;

        bool isTelemetryBusy() const{

            return telemetryBusy;

        }

        bool isTelemetryRunning() const;

        Q_INVOKABLE bool connectTelemetryUDP(int port);

        Q_INVOKABLE bool connectTelemetryTCP(const QString& address, int port);

        Q_INVOKABLE bool connectTelemetrySerial(const QString& device, int baudRate);

        Q_INVOKABLE void disconnectTelemetry();

        void updateTelemetry(const TelemetryData& snapshot);

        QStringList getVideoDevices() const;

        int getSelectedVideoDevice() const;

        bool isNetworkVideoSelected() const;

        Q_INVOKABLE QString makeRTSPUrl(const QString& address, const QString& port, const QString& stream) const;

        Q_INVOKABLE QVariantMap parseRTSPUrl(const QString& text) const;

        Q_INVOKABLE bool connectRTSP(const QString& text);

        Q_INVOKABLE void disconnectVideo();

        QString getVideoStatus() const;

        QStringList getVideoFormats() const{

            return labels(formats);

        }
        QStringList getVideoResolutions() const{

            return labels(resolutions);

        }
        QStringList getVideoFrameRates() const{

            return labels(frameRates);

        }

        int getSelectedVideoFormat() const{

            return selectedVideoFormat;

        }

        int getSelectedVideoResolution() const{

            return selectedVideoResolution;

        }

        int getSelectedVideoFrameRate() const{

            return selectedVideoFrameRate;

        }

        Q_INVOKABLE void selectVideoFormat(int index);

        Q_INVOKABLE void selectVideoResolution(int index);

        Q_INVOKABLE void selectVideoFrameRate(int index);

        Q_INVOKABLE void refreshVideoDevices();

        Q_INVOKABLE void selectVideoDevice(int index);

        ReceiverStatus update();

    signals:
        void videoDevicesChanged();
        void selectedVideoDeviceChanged();
        void videoStatusChanged();
        void videoModesChanged();
        void telemetryStatusChanged();

};
