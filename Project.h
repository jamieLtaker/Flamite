#pragma once
#include "DrawingLayer.h"
#include <Ultralight/Ultralight.h>
#include <GLFW/glfw3.h>
#include <vector>

using namespace ultralight;

class Project {
public:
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

    void UpdateLayerList();

    void LoadProject(const std::string& path);
    int width_;
    int height_;

private:

    RefPtr<Bitmap> bitmap_;
    RefPtr<ImageSource> source_;

    GLuint compositeTexture_ = 0;
    GLuint compositeFBO_ = 0;
    GLuint compositeVAO_ = 0;
    GLuint compositeVBO_ = 0;
    GLuint compositeEBO_ = 0;

    GLuint compositeShader_ = 0;


    void InitShaders();
    void InitCompositeGL();
};