#pragma once
#include <filesystem>


#include <GL/glew.h>
#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <iostream>
#include <map>
#include <vector>
#include "Project.h"



class Util {
public:

    static Project* active_project;

    static std::filesystem::path GetExecutableDir();

    static std::vector<GLuint> LoadTextureVec(const char* path);
    static bool ExtractBundle(const std::string& bundlePath, const std::string& outDir);
    static std::vector<GLuint> LoadGBR(const std::filesystem::path& path);
    static std::vector<GLuint> LoadGIH(const std::filesystem::path& path);
    static GLuint LoadPNG(const char* path);
    static std::vector<GLuint> LoadTextureVec(const std::filesystem::path& path);

    // Shader shit
    static GLuint CompileShader(GLenum type, const std::string& source);
    static GLuint LoadShaderProgram(const char* vertPath, const char* fragPath);

};