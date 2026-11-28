#ifndef LIMINAL_CAMERA_H
#define LIMINAL_CAMERA_H

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera {
public:
    glm::vec3 position{0.0f, 1.65f, 0.0f};
    glm::vec3 front{0.0f, 0.0f, -1.0f};
    glm::vec3 up{0.0f, 1.0f, 0.0f};
    glm::vec3 right{1.0f, 0.0f, 0.0f};
    glm::vec3 worldUp{0.0f, 1.0f, 0.0f};
    float yaw = -90.0f;
    float pitch = -3.0f;
    float zoom = 68.0f;

    glm::mat4 viewMatrix() const {
        return glm::lookAt(position, position + front, up);
    }

    void rotate(float xOffset, float yOffset) {
        constexpr float sensitivity = 0.085f;
        yaw += xOffset * sensitivity;
        pitch += yOffset * sensitivity;
        pitch = std::max(-82.0f, std::min(82.0f, pitch));
        updateVectors();
    }

    void setDirection(const glm::vec3& direction, float lookPitch = -3.0f) {
        const glm::vec3 flat = glm::normalize(glm::vec3(direction.x, 0.0f, direction.z));
        yaw = glm::degrees(std::atan2(flat.z, flat.x));
        pitch = lookPitch;
        updateVectors();
    }

    glm::vec3 flatFront() const {
        return glm::normalize(glm::vec3(front.x, 0.0f, front.z));
    }

    glm::vec3 flatRight() const {
        const glm::vec3 f = flatFront();
        return glm::normalize(glm::cross(f, worldUp));
    }

private:
    void updateVectors() {
        glm::vec3 next;
        next.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        next.y = std::sin(glm::radians(pitch));
        next.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        front = glm::normalize(next);
        right = glm::normalize(glm::cross(front, worldUp));
        up = glm::normalize(glm::cross(right, front));
    }
};

#endif

