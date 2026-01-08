#include <GLFW/glfw3.h>
#include <fstream>
#include <iostream>
#include <string>
#include <sstream>
#include <glm/glm.hpp>

#ifndef SHDR_HEADER
#define SHDR_HEADER

struct shader_src {
    std::string vert_src;
    std::string frag_src;
};

static shader_src parseShader(const std::string& filepath) {
    std::ifstream stream(filepath);

    enum class ShaderType {
        NONE = -1, VERTEX = 0, FRAGMENT = 1
    };

    std::string line;
    std::stringstream ss[2]; //sstream for our frag and vertex shader
    ShaderType type = ShaderType::NONE;

    while (getline(stream, line)) {
        if (line.find("#shader") != std::string::npos) {
            if (line.find("vertex") != std::string::npos) {
                type = ShaderType::VERTEX;
            }
            else if (line.find("fragment") != std::string::npos) {
                type = ShaderType::FRAGMENT;
            }
        }
        else {
            ss[(int)type] << line << '\n';
        }
    }

    return { ss[0].str(), ss[1].str() };
}

static unsigned int CompileShader(unsigned int type, const std::string& source) {
    unsigned int id = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(id, 1, &src, nullptr);
    glCompileShader(id);

    int result;
    glGetShaderiv(id, GL_COMPILE_STATUS, &result);
    if (result == GL_FALSE) {
        int length;

        glGetShaderiv(id, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> message(length);

        glGetShaderInfoLog(id, length, &length, message.data());
        std::cerr << "FAILED SHADER COMPILING: " << (type == GL_VERTEX_SHADER ? "Vertex" : "Fragment") << " shader" << std::endl;
        std::cerr << message.data() << std::endl;
        std::cerr << "Shader source:" << std::endl;
        std::cerr << source << std::endl;

        glDeleteShader(id);
        return 0;
    }

    return id;
}

static unsigned int CreateShader(const std::string& vertShader, const std::string& fragShader) {
    unsigned int prog = glCreateProgram();
    if (prog == 0) {
        std::cerr << "Failed to create shader program" << std::endl;
        return 0;
    }

    unsigned int vs = CompileShader(GL_VERTEX_SHADER, vertShader);
    if (vs == 0) {
        glDeleteProgram(prog);
        return 0;
    }

    unsigned int fs = CompileShader(GL_FRAGMENT_SHADER, fragShader);
    if (fs == 0) {
        glDeleteShader(vs);
        glDeleteProgram(prog);
        return 0;
    }

    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    // Check for linking errors
    int success;
    glGetProgramiv(prog, GL_LINK_STATUS, &success);
    if (!success) {
        int length;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> infoLog(length);
        glGetProgramInfoLog(prog, length, NULL, infoLog.data());
        std::cerr << "ERROR: Shader program linking failed\n" << infoLog.data() << std::endl;

        glDeleteShader(vs);
        glDeleteShader(fs);
        glDeleteProgram(prog);
        return 0;
    }

    glValidateProgram(prog);

    // Check for validation errors
    glGetProgramiv(prog, GL_VALIDATE_STATUS, &success);
    if (!success) {
        int length;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> infoLog(length);
        glGetProgramInfoLog(prog, length, NULL, infoLog.data());
        std::cerr << "WARNING: Shader program validation failed\n" << infoLog.data() << std::endl;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);

    return prog;
}

#endif