#pragma once
#define STB_IMAGE_IMPLEMENTATION
#include <GLFW/glfw3.h>
#include <fstream>
#include <iostream>
#include <string>
#include <sstream>
#include <glm.hpp>
#include <filesystem>
#include <stb/stb_image.h>

#ifndef TEXTURE_HEADER
#define TEXTURE_HEADER

class Texture {
    unsigned int ID;
    unsigned char* data = nullptr;
    int width, height, nrChannels;
    GLenum format = GL_RGBA; 

public:

    ~Texture() {
        if (data) {
            stbi_image_free(data);
            data = nullptr;
        }
        glDeleteTextures(1, &ID);
    }

    void load(const char* path) {
         if (data) {
            stbi_image_free(data);
            data = nullptr;
        }

        std::filesystem::path p(path);
        if (!std::filesystem::exists(p)) {
            std::cerr << "Texture file not found: " << p << std::endl;
            return;
        }

        stbi_set_flip_vertically_on_load(true);
        data = stbi_load(path, &width, &height, &nrChannels, 0);
        if (!data) {
            std::cerr << "Failed to load texture: " << p << std::endl;
            return;
        }

        if (nrChannels == 1) format = GL_RED;
        else if (nrChannels == 3) format = GL_RGB;
        else if (nrChannels == 4) format = GL_RGBA;
        else format = GL_RGBA;

        if (ID) glDeleteTextures(1, &ID);
        glGenTextures(1, &ID);
        glBindTexture(GL_TEXTURE_2D, ID);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    void activate() const {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ID);
    }

    unsigned int getID() const {
        return ID;
    }

    int getWidth() const { return width; }
    int getHeight() const { return height; }
    int getChannels() const { return nrChannels; }
};

#endif