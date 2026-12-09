#pragma once
#include "DrawingLayer.h"
#include <Ultralight/Ultralight.h>
#include <GLFW/glfw3.h>
#include <vector>

using namespace ultralight;

class Project {
public:
    //static DrawingLayer* layer;           // current active drawing layer (optional)
    static RefPtr<View> view;

    static GLFWwindow* drawingWindow;
    static GLFWwindow* ultralightWindow;

    std::vector<DrawingLayer*> layers;
    DrawingLayer* active_layer;

    Project(int width, int height);
    ~Project() = default;

    // ViewListener
    void OnUpdate();

    void Composite();
    void UploadToUltralight();
    bool needsComposite = true;

private:
    int width_;
    int height_;

    RefPtr<Bitmap> bitmap_;
    RefPtr<ImageSource> source_;

    GLuint compositeTexture_ = 0;
    GLuint compositeFBO_ = 0;
    GLuint compositeVAO_ = 0;
    GLuint compositeVBO_ = 0;
    GLuint compositeEBO_ = 0;


    void InitCompositeGL();
};