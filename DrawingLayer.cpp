
#include "DrawingLayer.h"
#include <iostream>



#include "Util.h"


GLuint DrawingLayer::program_ = 0;



void DrawingLayer::InitShaders() {

  auto compile = [](GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
  };

  /// Usage
  auto exeDir = Util::GetExecutableDir();
  auto shaderPath = exeDir / "shaders";
  program_ = Util::LoadShaderProgram(
    (shaderPath / "basic.vert").c_str(),
    (shaderPath / "brush.frag").c_str()
  );
}





DrawingLayer::DrawingLayer(int width, int height)
  : width_(width), height_(height) {
  InitGL();
  InitShaders();
  //Util::active_project->UpdateLayerList();
}

DrawingLayer::~DrawingLayer() {
  glDeleteFramebuffers(1, &fbo_);
  glDeleteTextures(1, &texture_);
  glDeleteBuffers(1, &vbo_);
  glDeleteVertexArrays(1, &vao_);
  glDeleteProgram(program_);
}

void DrawingLayer::InitGL() {
  glGenTextures(1, &texture_);
  glBindTexture(GL_TEXTURE_2D, texture_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width_, height_, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  glGenFramebuffers(1, &fbo_);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                         GL_TEXTURE_2D, texture_, 0);

  // Clear to transparent/dark
  glViewport(0, 0, width_, height_);
  glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);

  glGenVertexArrays(1, &vao_);
  glGenBuffers(1, &vbo_);

  glBindVertexArray(vao_);
glBindBuffer(GL_ARRAY_BUFFER, vbo_);
}
void DrawingLayer::StampBrush(float x, float y, float size, GLuint brushTexture, float brushOpacity) {
  // Bind canvas FBO
  glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
  glViewport(0, 0, width_, height_);

  // Clean state for the stamp
  glDisable(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_SCISSOR_TEST);
 glEnable(GL_BLEND);
glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

  // Clip-space position and half-size
  float cx = (x / (float)width_)  * 2.0f - 1.0f;
  float cy = 1.0f - (y / (float)height_) * 2.0f;
  float hx = (size / (float)width_)  * 2.0f;
  float hy = (size / (float)height_) * 2.0f;

  // Two triangles forming a quad
  float verts[] = {
    cx - hx, cy - hy,  0.0f, 0.0f,
    cx + hx, cy - hy,  1.0f, 0.0f,
    cx + hx, cy + hy,  1.0f, 1.0f,

    cx - hx, cy - hy,  0.0f, 0.0f,
    cx + hx, cy + hy,  1.0f, 1.0f,
    cx - hx, cy + hy,  0.0f, 1.0f,
  };

  // Shader
  glUseProgram(program_);

  // Brush texture on unit 0
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, brushTexture);
  GLint brushLoc = glGetUniformLocation(program_, "uBrush");
  if (brushLoc >= 0)
    glUniform1i(brushLoc, 0);

  // Optional solid color (if your shader uses it)
  GLint colorLoc = glGetUniformLocation(program_, "uColor");
  if (colorLoc >= 0)
    glUniform4f(colorLoc, 0.0f, 0.0f, 0.0f, brushOpacity);


  // VAO / VBO
  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);

  // Position (location = 0)
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);

  // UV (location = 1)
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
  glEnableVertexAttribArray(1);

  // Draw
  glDrawArrays(GL_TRIANGLES, 0, 6);

  // Cleanup
  glBindVertexArray(0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
DrawingLayer* DrawingLayer::LoadLayer(psd_document_t* doc, int i, int canvasWidth, int canvasHeight) {
    if (!doc) return nullptr;

    // Correct signature: name is written out through pointers
    const uint8_t* nameBytes = nullptr;
    size_t nameLen = 0;
    psd_document_get_layer_name(doc, i, &nameBytes, &nameLen);

    int top, left, bottom, right;
    psd_document_get_layer_bounds(doc, i, &top, &left, &bottom, &right);

    int layerWidth  = right - left;
    int layerHeight = bottom - top;
    if (layerWidth <= 0 || layerHeight <= 0) return nullptr;

    // Correct signature: size is passed by value, out size is a pointer
    size_t bufSize = 0;
    psd_document_render_layer_rgba8(doc, i, nullptr, 0, &bufSize);
    if (bufSize == 0) return nullptr;

    std::vector<uint8_t> pixels(bufSize);
    psd_status_t status = psd_document_render_layer_rgba8(
        doc, i, pixels.data(), bufSize, &bufSize
    );
    if (status != PSD_OK) return nullptr;

    DrawingLayer* layer = new DrawingLayer(canvasWidth, canvasHeight);

    glBindTexture(GL_TEXTURE_2D, layer->GetTexture());
    // Upload at 0,0 for testing (ignore layer offset for now)
glTexSubImage2D(GL_TEXTURE_2D, 0,
                0, 0,
                layerWidth, layerHeight,
                GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

std::cout << "Doc: " << canvasWidth << "x" << canvasHeight << "\n";
std::cout << "Layer " << i << ": "
          << left << "," << top << " "
          << layerWidth << "x" << layerHeight
          << " bufSize=" << bufSize << "\n";

    if (nameBytes && nameLen > 0) {
        layer->name = std::string(reinterpret_cast<const char*>(nameBytes), nameLen);
    }

    return layer;
}