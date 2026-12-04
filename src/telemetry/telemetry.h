#pragma once

#include <QObject>
#include <QUdpSocket>
#include <QTcpSocket>
#include <QSerialPort>
#include <chrono>
#include <cmath>
#include <mutex>
#include <optional>
#include <mavlink_types.h>

enum class TelemetryStatus{

    Inactive,
    Connecting,
    Waiting,
    Receiving,
    Stalled,
    Disconnected,
    Error

};

struct TelemetryData{

    float pitchRad = NAN;
    float rollRad = NAN;

    float airspeedMps = NAN;
    float headingDeg = NAN;
    float altitudeMslM = NAN;
    float verticalSpeedMps = NAN;

    float altitudeAglM = NAN;
    bool linkConnected = false;
    TelemetryStatus status = TelemetryStatus::Inactive;

};

class TelemetryReceiver : public QObject{

    private:
        QUdpSocket* udpSocket = nullptr;
        QTcpSocket* tcpSocket = nullptr;
        QSerialPort* serialPort = nullptr;

        mavlink_message_t parserBuffer{};
        mavlink_status_t parserStatus{};

        TelemetryData data;
        mutable std::mutex mutex;

        std::optional<std::chrono::steady_clock::time_point> lastMessageTime;

        void setStatus(TelemetryStatus status);

        void processMessage(const mavlink_message_t& message);

        void processBytes(const QByteArray& bytes);

    public:
        bool startUDP(quint16 port);

        bool startTCP(const QString& host, quint16 port);

        bool startSerial(const QString& device, qint32 baudRate);

        void stop();

        TelemetryData getData() const;

};

class Telemetry : public QObject{

    private:
        Q_OBJECT

        Q_PROPERTY(float pitch_rad READ getPitchRad NOTIFY pitchRadChanged)
        Q_PROPERTY(float roll_rad READ getRollRad NOTIFY rollRadChanged)
        Q_PROPERTY(float airspeed_m_s READ getAirspeedMps NOTIFY airspeedMpsChanged)
        Q_PROPERTY(float heading_deg READ getHeadingDeg NOTIFY headingDegChanged)
        Q_PROPERTY(float altitude_msl_m READ getAltitudeMslM NOTIFY altitudeMslMChanged)
        Q_PROPERTY(float vertical_speed_m_s READ getVerticalSpeedMps NOTIFY verticalSpeedMpsChanged)
        Q_PROPERTY(float altitude_agl_m READ getAltitudeAglM NOTIFY altitudeAglMChanged)
        Q_PROPERTY(bool link_connected READ getLinkConnected NOTIFY linkConnectedChanged)

        TelemetryData data;

        static bool changed(float previous, float current);

    public:
        float getPitchRad() const{

            return data.pitchRad;

        }

        float getRollRad() const{

            return data.rollRad;

        }

        float getAirspeedMps() const{

            return data.airspeedMps;

        }

        float getHeadingDeg() const{

            return data.headingDeg;

        }

        float getAltitudeMslM() const{

            return data.altitudeMslM;

        }

        float getVerticalSpeedMps() const{

            return data.verticalSpeedMps;

        }

        float getAltitudeAglM() const{

            return data.altitudeAglM;

        }

        bool getLinkConnected() const{

            return data.linkConnected;

        }

        void update(const TelemetryData& snapshot);

    signals:
        void pitchRadChanged();
        void rollRadChanged();
        void airspeedMpsChanged();
        void headingDegChanged();
        void altitudeMslMChanged();
        void verticalSpeedMpsChanged();
        void altitudeAglMChanged();
        void linkConnectedChanged();
        void updated();

};
