#pragma once

#include <QQuickItem>
#include <QQmlEngine>
#include <QDir>
#include <QJsonObject>
#include <QMap>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QVariant>
#include <QUrl>
#include <QMatrix4x4>

class LayoutTranslation : public QQuickTransform{

    private:
        QPointF offset;

    public:
        explicit LayoutTranslation(QObject* parent) : QQuickTransform(parent){
        }
        void setOffset(QPointF value){

            if (offset != value){

                offset = value;
                update();

            }

        }
        void applyTo(QMatrix4x4* matrix) const override;

};

class Instrument : public QQuickItem{

    private:
        Q_OBJECT
        Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
        Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
        QString label, details;
        LayoutTranslation* translation = nullptr;

    public:
        explicit Instrument(QQuickItem* parent = nullptr) : QQuickItem(parent){
        }

        QString name() const{

            return label;

        }

        QString description() const{

            return details;

        }
        void setName(const QString& value){

            if (label != value){

                label = value;
                emit nameChanged();

            }

        }
        void setDescription(const QString& value){

            if (details != value){

                details = value;
                emit descriptionChanged();

            }

        }
        void setLayoutOffset(QPointF offset);

    signals:
        void nameChanged();
        void descriptionChanged();

};

class HUDManager : public QObject{

    private:
        Q_OBJECT
        Q_PROPERTY(QStringList projects READ projects NOTIFY projectsChanged)
        Q_PROPERTY(QString selectedProject READ selectedProject NOTIFY projectChanged)
        Q_PROPERTY(QVariantList instruments READ instruments NOTIFY instrumentsChanged)
        Q_PROPERTY(QString error READ error NOTIFY errorChanged)
        Q_PROPERTY(bool layoutDamaged READ layoutDamaged NOTIFY projectChanged)

        QQmlEngine* engine = nullptr;
        QPointer<QQuickItem> host, root;
        QMap<QString, QPointer<Instrument>> items;
        QJsonObject overrides;
        QStringList names;
        QString project, message;
        bool damaged = false;
        const QString directory = QDir::current().absoluteFilePath("huds");
        QSet<QString> collapsed;

        QString projectPath(const QString& name) const{

            return QDir(directory).filePath(name);

        }

        QString parentName(Instrument* item) const;
        void reportError(const QString& value){

            message = value;
            emit errorChanged();

        }

        bool validName(const QString& name) const;

        QList<Instrument*> siblingInstruments(QQuickItem* parent) const;
        bool collectInstruments(QQuickItem* current, QQuickItem* candidate, QMap<QString, QPointer<Instrument>>& found,
                     QString& reason);

        QQuickItem* createHUD(const QString& path, QMap<QString, QPointer<Instrument>>& found, QString& reason);
        static bool copyTree(const QString& from, const QString& to);
        QJsonObject readLayout(const QString& path, bool& invalid);
        QJsonObject reconcileLayout(QJsonObject data, const QMap<QString, QPointer<Instrument>>& found);
        void applyLayout(QQuickItem* candidate, const QMap<QString, QPointer<Instrument>>& found, const QJsonObject& data);
        bool saveLayout(const QString& name, const QJsonObject& data);
        void replaceHUD(QQuickItem* candidate, QMap<QString, QPointer<Instrument>> found);
        QJsonObject instrumentLayout(Instrument* instrument) const;

    public:
        QStringList projects() const{

            return names;

        }

        QString selectedProject() const{

            return project;

        }

        QString error() const{

            return message;

        }

        bool layoutDamaged() const{

            return damaged;

        }
        QVariantList instruments() const;
        void initialize(QQmlEngine& qmlEngine, QQuickItem* container);
        Q_INVOKABLE void refresh();
        Q_INVOKABLE void clearError(){

            message.clear();
            emit errorChanged();

        }
        Q_INVOKABLE bool selectProject(const QString& name);
        Q_INVOKABLE bool importProject(const QUrl& url);
        Q_INVOKABLE void toggleExpanded(const QString& name);
        Q_INVOKABLE void toggleVisible(const QString& name);
        Q_INVOKABLE void moveLayer(const QString& name, int direction);

    signals:
        void projectsChanged();
        void projectChanged();
        void instrumentsChanged();
        void errorChanged();

};
