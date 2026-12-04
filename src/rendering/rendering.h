#pragma once

#include <gst/gst.h>
#include <QAbstractAnimation>
#include <QElapsedTimer>
#include <QWindow>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLContext>
#include <QEvent>
#include <QQuickRenderControl>
#include <QQuickWindow>
#include <QQmlEngine>
#include <QQuickItem>
#include <functional>

class AnimationClock : public QAnimationDriver{

    private:
        QElapsedTimer wall;
        qint64 time = 0, previous = 0;

    public:
        AnimationClock(){

            wall.start();

        }
        qint64 elapsed() const override{

            return time;

        }
        void advance() override;

};

struct TextureView{

    GLuint id = 0;
    int width = 0;
    int height = 0;

};

class VideoTexture : protected QOpenGLFunctions_3_3_Core{

    private:
        GLuint texture = 0;
        int width = 0;
        int height = 0;

    public:
        bool update(GstSample* sample);

        TextureView getTexture() const;

};

class Window : public QWindow{

    public:
        std::function<void()> onUpdate;
        std::function<void(QEvent*)> onInput;

        Window(int width, int height, const char* title);

    protected:
        void exposeEvent(QExposeEvent*) override;

        bool event(QEvent* event) override;

};

class Renderer : protected QOpenGLFunctions_3_3_Core{

    private:
        GLuint texture = 0;

        int width = 0;
        int height = 0;

        bool initialized = false;

        QQuickRenderControl renderControl;
        QQmlEngine engine;
        QQuickWindow quickWindow;

        QQuickItem* rootItem = nullptr;

        bool initialize();

        void resizeTarget(int targetWidth, int targetHeight, qreal devicePixelRatio);

    public:
        Renderer(QOpenGLContext& context);

        bool load(const QString& file);

        QQmlEngine& getEngine(){

            return engine;

        }
        QQuickItem* getRoot() const{

            return rootItem;

        }

        void handleInput(QEvent* event);

        bool render(int logicalWidth, int logicalHeight, qreal devicePixelRatio);

        TextureView getTexture() const;

        void setContextProperty(const QString& name, QObject* object);

};

class Composer : protected QOpenGLFunctions_3_3_Core{

    private:
        QOpenGLShaderProgram program;
        GLuint vertexArray = 0;
        bool initialized = false;

        bool initialize();

    public:
        bool composeTextures(const TextureView& video, const TextureView& hud, int targetWidth, int targetHeight);

};
