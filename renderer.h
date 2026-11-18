#pragma once

#include "shaders.h"
#include "math.h"
#include "world.h"

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

class renderer {
private:
    float timeValue;

    glm::mat4 model;
    unsigned int shaderProgram;

    const world& gameWorld;

    void setMat4(const std::string& name, const glm::mat4& mat) const;
    void setInt(const std::string& name, int value) const;

public:
    renderer(unsigned int shaderProgram, const world& gameWorld);

    ~renderer() {    };

    void render(unsigned int VAO);
};