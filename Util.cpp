#include "Util.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "miniz.h"
#include <filesystem>
#include <iostream>
#include <unistd.h>


#include <fstream>
#include <sstream>

Project* Util::active_project = nullptr;

std::filesystem::path Util::GetExecutableDir() {
  char result[PATH_MAX];
  ssize_t count = readlink("/proc/self/exe", result, PATH_MAX);
  if (count != -1) {
    return std::filesystem::path(std::string(result, count)).parent_path();
  }
  return std::filesystem::current_path(); // fallback
}

std::string LoadFile(const char* path) {
  std::ifstream file(path);
  if (!file.is_open()) {
    std::cerr << "Failed to open shader: " << path << "\n";
    return "";
  }
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}







std::vector<GLuint> Util::LoadGBR(const std::filesystem::path& path) {
  std::vector<GLuint> texes;

  std::ifstream file(path, std::ios::binary);
  if (!file) {
    std::cerr << "Failed to open GBR: " << path << "\n";
    return texes;
  }

  uint32_t header_size_be = 0;
  file.read(reinterpret_cast<char*>(&header_size_be), 4);
  uint32_t header_size = __builtin_bswap32(header_size_be);  // swap to little-endian
  //std::cout << "header_size = " << header_size << " for " << path << "\n";
  if (header_size < 20 || header_size > 1024) {  // sanity check
    std::cerr << "Bad header size in GBR: " << path << "\n";
    return texes;
  }

  uint32_t version = 0, width = 0, height = 0, bytes = 0;
  file.read(reinterpret_cast<char*>(&version), 4);


  uint32_t width_be, height_be;
  file.read(reinterpret_cast<char*>(&width_be), 4);
  file.read(reinterpret_cast<char*>(&height_be), 4);
  width  = __builtin_bswap32(width_be);
  height = __builtin_bswap32(height_be);


  uint32_t bytes_raw = 0;
  file.read(reinterpret_cast<char*>(&bytes_raw), 4);
  bytes = __builtin_bswap32(bytes_raw);


  char magic[4] = {};
  file.read(magic, 4);
  if (std::string(magic, 4) != "GIMP") {
    std::cerr << "Not a valid GBR file: " << path << "\n";
    return texes;
  }

  // Sanity checks – prevent bad_alloc
  if (width == 0 || height == 0 || width > 4096 || height > 4096 || bytes > 4) {
    std::cerr << "Invalid GBR dimensions: " << width << "x" << height
              << " bytes=" << bytes << " (" << path << ")\n";
    return texes;
  }

  // Skip the rest of the header
  file.seekg(header_size, std::ios::beg);

  size_t pixelCount = static_cast<size_t>(width) * height * bytes;
  std::vector<unsigned char> data(pixelCount);
  file.read(reinterpret_cast<char*>(data.data()), pixelCount);

  if (!file) {
    std::cerr << "Failed to read pixel data from GBR: " << path << "\n";
    return texes;
  }

  // Convert to RGBA (assuming grayscale for now)
  std::vector<unsigned char> rgba(width * height * 4);
  if (bytes == 1) {
    for (size_t i = 0; i < width * height; i++) {
      unsigned char v = data[i];
      rgba[i*4 + 0] = v;
      rgba[i*4 + 1] = 255 - v;
      rgba[i*4 + 2] = 255 - v;
      rgba[i*4 + 3] = 255;
    }
  } else {
    // TODO: handle other color depths if needed
    std::cerr << "Unsupported GBR color depth: " << bytes << "\n";
    return texes;
  }

  GLuint tex;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
glGenerateMipmap(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, 0);

  texes.push_back(tex);
  return texes;
}


std::vector<GLuint> Util::LoadGIH(const std::filesystem::path& path) {
  std::vector<GLuint> texes;

  std::ifstream file(path, std::ios::binary);
  if (!file) {
    std::cerr << "Failed to open GIH: " << path << "\n";
    return texes;
  }

  // Read the whole file (GIH files are small)
  std::string content((std::istreambuf_iterator<char>(file)),
                      std::istreambuf_iterator<char>());

  // Find the first "GIMP" magic
  auto pos = content.find("GIMP");
  if (pos == std::string::npos || pos < 20) {
    std::cerr << "No GIMP magic found in " << path << "\n";
    return texes;
  }

  // Seek to 20 bytes before the magic (start of the GBR-style header)
  file.clear();
  file.seekg(static_cast<std::streamoff>(pos) - 20);

  auto read_be32 = [](std::ifstream& f) -> uint32_t {
    uint32_t v = 0;
    f.read(reinterpret_cast<char*>(&v), 4);
    return __builtin_bswap32(v);
  };

  // Now read layers the same way as GBR
  // After you've loaded the whole file into `content` and found the first pos...

  size_t search_from = 0;
  while (true) {
    auto pos = content.find("GIMP", search_from);
    if (pos == std::string::npos || pos < 20) break;

    // Seek to the start of this layer’s header
    file.clear();
    file.seekg(static_cast<std::streamoff>(pos) - 20);

    uint32_t header_size = read_be32(file);
    if (header_size < 20 || header_size > 8192) {
      search_from = pos + 4;
      continue;
    }

    uint32_t version = read_be32(file);
    uint32_t width   = read_be32(file);
    uint32_t height  = read_be32(file);
    uint32_t bytes   = read_be32(file);

    char magic[4] = {};
    file.read(magic, 4);
    if (std::string(magic, 4) != "GIMP") {
      search_from = pos + 4;
      continue;
    }

    if (width == 0 || height == 0 || width > 4096 || height > 4096) {
      search_from = pos + 4;
      continue;
    }

    file.seekg(header_size - 20, std::ios::cur);

    size_t pixelCount = static_cast<size_t>(width) * height;
    std::vector<unsigned char> data(pixelCount);
    file.read(reinterpret_cast<char*>(data.data()), pixelCount);
    if (!file) {
      search_from = pos + 4;
      continue;
    }

    // Convert and create texture (same as before)
    std::vector<unsigned char> rgba(pixelCount * 4);
    for (size_t i = 0; i < pixelCount; i++) {
      unsigned char v = data[i];
      rgba[i*4 + 0] = v;
      rgba[i*4 + 1] = 255 - v;
      rgba[i*4 + 2] = 255 - v;
      rgba[i*4 + 3] = 255;
    }

    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
                GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    texes.push_back(tex);

    // Continue searching after this magic
    search_from = pos + 4;
  }

  //std::cout << "Loaded " << texes.size() << " layers from " << path << "\n";
  return texes;
}



GLuint Util::LoadPNG(const char* path) {
  int w, h, channels;
  unsigned char* data = stbi_load(path, &w, &h, &channels, 1);  // force 1 channel
  if (!data) {
      std::cerr << "stbi error: " << stbi_failure_reason() << "\n";
      return 0;
  }


int pixelCount = w * h;
int comps = 1; // change to 1 if you loaded greyscale

for (int i = 0; i < pixelCount; ++i) {
    unsigned char* px = data + i * comps;
    for (int c = 0; c < comps; ++c) {
        px[c] = 255 - px[c];   // invert each channel
    }
}

  GLuint tex;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);

  // Upload as GL_RED (or GL_R8)
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, data);

  // Optional: make .r, .g, .b all return the greyscale value, and .a = 1
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_RED);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_RED);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);

  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenerateMipmap(GL_TEXTURE_2D);

  stbi_image_free(data);
  return tex;
}





std::vector<GLuint> Util::LoadTextureVec(const std::filesystem::path& path) {
  std::string ext = path.extension().string();

  // Make extension comparison case-insensitive
  for (char& c : ext) c = std::tolower(c);

  if (ext == ".gbr")
    return LoadGBR(path);

  if (ext == ".png")
    return {LoadPNG(path.c_str())};   // your PNG loader

  if (ext == ".gih")
    return LoadGIH(path);

  std::cerr << "Unsupported texture format: " << path << "\n";
  return {};
}

bool Util::ExtractBundle(const std::string& bundlePath, const std::string& outDir) {
  mz_zip_archive zip;
  memset(&zip, 0, sizeof(zip));

  if (!mz_zip_reader_init_file(&zip, bundlePath.c_str(), 0)) {
    std::cerr << "Failed to open bundle: " << bundlePath << "\n";
    return false;
  }

  std::error_code ec;
  std::filesystem::create_directories(outDir, ec);
  if (ec) {
    std::cerr << "Failed to create out dir: " << ec.message() << "\n";
    mz_zip_reader_end(&zip);
    return false;
  }

  int fileCount = (int)mz_zip_reader_get_num_files(&zip);
  std::cout << "Extracting " << fileCount << " entries...\n";

  for (int i = 0; i < fileCount; i++) {
    mz_zip_archive_file_stat stat;
    if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
      std::cerr << "Failed to stat file " << i << "\n";
      continue;
    }

    std::filesystem::path outPath = std::filesystem::path(outDir) / stat.m_filename;

    if (mz_zip_reader_is_file_a_directory(&zip, i)) {
      std::filesystem::create_directories(outPath, ec);
    } else {
      std::filesystem::create_directories(outPath.parent_path(), ec);

      if (!mz_zip_reader_extract_to_file(&zip, i, outPath.string().c_str(), 0)) {
        std::cerr << "Failed to extract: " << stat.m_filename << "\n";
      }
    }
  }

  // Force the OS to finish writing
#ifdef __linux__
sync();  // or fsync on the directory
#endif

  mz_zip_reader_end(&zip);
  std::cout << "Extraction complete\n";
  return true;
}










// #############################
// SHADER SHIT
//###########################

GLuint Util::CompileShader(GLenum type, const std::string& source) {
  GLuint shader = glCreateShader(type);
  const char* src = source.c_str();
  glShaderSource(shader, 1, &src, nullptr);
  glCompileShader(shader);

  // Optional: check errors
  GLint success;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
  if (!success) {
    char log[512];
    glGetShaderInfoLog(shader, 512, nullptr, log);
    std::cerr << "Shader compile error:\n" << log << "\n";
  }
  return shader;
}

GLuint Util::LoadShaderProgram(const char* vertPath, const char* fragPath) {
  std::string vertSrc = LoadFile(vertPath);
  std::string fragSrc = LoadFile(fragPath);
  if (vertSrc.empty() || fragSrc.empty()) return 0;

  GLuint vert = CompileShader(GL_VERTEX_SHADER, vertSrc);
  GLuint frag = CompileShader(GL_FRAGMENT_SHADER, fragSrc);

  GLuint program = glCreateProgram();
  glAttachShader(program, vert);
  glAttachShader(program, frag);
  glLinkProgram(program);

  // Optional: check link errors
  GLint success;
  glGetProgramiv(program, GL_LINK_STATUS, &success);
  if (!success) {
    char log[512];
    glGetProgramInfoLog(program, 512, nullptr, log);
    std::cerr << "Program link error:\n" << log << "\n";
  }

  glDeleteShader(vert);
  glDeleteShader(frag);
  return program;
}