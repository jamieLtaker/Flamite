#pragma once
#include <GL/glew.h>
#include <Ultralight/ImageSource.h>
#include <vector>
#include <string>
extern "C" {
#include <openpsd/psd.h>
#include <openpsd/psd_stream.h>
#include <openpsd/psd_error.h>
}

using ultralight::RefPtr;

class DrawingLayer {
public:
  DrawingLayer(int width, int height);
  ~DrawingLayer();

  // Draw a textured line from A to B
  /*void DrawTexturedLine(float x1, float y1, float x2, float y2,
                        float thickness, GLuint brushTexture);*/
  void StampBrush(float x, float y, float size, GLuint brushTexture, float brushOpacity);

  // Upload current canvas to Ultralight ImageSource
  //void UploadToUltralight();

  RefPtr<ultralight::ImageSource> GetImageSource() const { return source_; }

  // In DrawingLayer.h — add this public method
  GLuint GetTexture() const { return texture_; }
  int GetWidth() const { return width_; }
  int GetHeight() const { return height_; }
  static DrawingLayer* LoadLayer(psd_document_t* doc, int i, int canvasWidth, int canvasHeight);

  float opacity = 1.0;
  std::string name = "Layer1";

   static GLuint program_;
private:
    void InitShaders();
  void InitGL();

  int width_, height_;

  GLuint fbo_ = 0;
  GLuint texture_ = 0;
  GLuint vao_ = 0, vbo_ = 0;

  GLuint resolveTexture_ = 0;   // regular texture for readback
  GLuint resolveFBO_ = 0;       // regular FBO for resolve

  ultralight::RefPtr<ultralight::Bitmap> bitmap_;
  ultralight::RefPtr<ultralight::ImageSource> source_;
};

