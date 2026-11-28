#ifndef LIMINAL_SHADER_H
#define LIMINAL_SHADER_H

#include <glad/glad.h>

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

class Shader {
public:
    unsigned int id = 0;

    Shader(const std::string& vertexFile, const std::string& fragmentFile) {
        const std::string vertexPath = resolvePath(vertexFile);
        const std::string fragmentPath = resolvePath(fragmentFile);
        const std::string vertexCode = readFile(vertexPath);
        const std::string fragmentCode = readFile(fragmentPath);

        const unsigned int vertex = compile(GL_VERTEX_SHADER, vertexCode, vertexPath);
        const unsigned int fragment = compile(GL_FRAGMENT_SHADER, fragmentCode, fragmentPath);

        id = glCreateProgram();
        glAttachShader(id, vertex);
        glAttachShader(id, fragment);
        glLinkProgram(id);

        int success = 0;
        glGetProgramiv(id, GL_LINK_STATUS, &success);
        if (!success) {
            char info[2048] = {};
            glGetProgramInfoLog(id, static_cast<GLsizei>(sizeof(info)), nullptr, info);
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            throw std::runtime_error(std::string("Shader program link failed:\n") + info);
        }

        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }

    ~Shader() {
        if (id != 0) {
            glDeleteProgram(id);
        }
    }

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void use() const { glUseProgram(id); }

    void setInt(const std::string& name, int value) const {
        glUniform1i(glGetUniformLocation(id, name.c_str()), value);
    }

    void setFloat(const std::string& name, float value) const {
        glUniform1f(glGetUniformLocation(id, name.c_str()), value);
    }

    void setVec3(const std::string& name, const glm::vec3& value) const {
        glUniform3fv(glGetUniformLocation(id, name.c_str()), 1, glm::value_ptr(value));
    }

    void setMat4(const std::string& name, const glm::mat4& value) const {
        glUniformMatrix4fv(glGetUniformLocation(id, name.c_str()), 1, GL_FALSE,
                          glm::value_ptr(value));
    }

private:
    static std::string readFile(const std::string& path) {
        std::ifstream stream(path, std::ios::in | std::ios::binary);
        if (!stream) {
            throw std::runtime_error("Cannot open shader file: " + path);
        }
        std::ostringstream buffer;
        buffer << stream.rdbuf();
        return buffer.str();
    }

    static std::string resolvePath(const std::string& relative) {
        const std::vector<std::string> candidates = {
            relative,
            "../" + relative,
            "../../" + relative,
            "../../../" + relative
        };
        for (const std::string& candidate : candidates) {
            std::ifstream test(candidate);
            if (test.good()) {
                return candidate;
            }
        }
        throw std::runtime_error("Shader file not found: " + relative);
    }

    static unsigned int compile(unsigned int type, const std::string& source,
                                const std::string& label) {
        const unsigned int shader = glCreateShader(type);
        const char* code = source.c_str();
        glShaderSource(shader, 1, &code, nullptr);
        glCompileShader(shader);

        int success = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success) {
            char info[2048] = {};
            glGetShaderInfoLog(shader, static_cast<GLsizei>(sizeof(info)), nullptr, info);
            glDeleteShader(shader);
            throw std::runtime_error("Shader compile failed (" + label + "):\n" + info);
        }
        return shader;
    }
};

#endif

