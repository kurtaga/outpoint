#pragma once

#include <iostream>
#include <cstdint>
#include <utility>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/string_cast.hpp>

namespace core
{

	struct CameraState {
		glm::mat4 view;           // 64B
		glm::mat4 proj;           // 64B
		glm::mat4 viewProjection; // 64B
		glm::vec2 focal;          // 8B
		glm::vec2 viewport;       // 8B
		alignas(16) glm::vec3 position;

		CameraState(
			const glm::mat4& v,
			const glm::mat4& p,
			const glm::mat4& vp,
			const glm::vec2& viewport_,
			const glm::vec2& focal_,
			const glm::vec3& pos)
			:
			view(v),
			proj(p),
			viewProjection(vp),
			viewport(viewport_),
			focal(focal_),
			position(pos)
		{
		}
	};

	class Camera
	{
	public:
		Camera(uint32_t width, uint32_t height, float fov, float nearPlane, float farPlane,
			glm::vec3 target, float targetDistance, float yaw, float pitch);
		~Camera() = default;

		void resize(uint32_t width, uint32_t height);

		void update();

		// Seterrs
		void setQuaternion(const glm::quat& q) { m_quaternion = q; }
		void setQuaternionFromEuler(float yaw, float pitch);
		void setTargetDistance(float targetDistance);
		void setPosition(const glm::vec3& position) { m_position = position; }

		// Getters
		uint32_t getWidth() const { return m_width; }
		uint32_t getHeight() const { return m_height; }
		float getAspectRatio() const { return m_aspectRatio; }
		float getFov() const { return m_fov; }
		std::pair<float, float> getFocal() const;
		float getNearPlane() const { return m_nearPlane; }
		glm::vec3 getPosition() const { return m_position; }
		glm::mat4 getViewMatrix() const;
		glm::mat4 getInverseViewMatrix() const;
		glm::mat4 getProjectionMatrix() const { return m_projectionMatrix; }
		glm::mat4 getViewProjectionMatrix() const { return m_projectionMatrix * getViewMatrix(); }
		glm::quat getQuaternion() const { return m_quaternion; }
		float getTargetDistance() const { return m_targetDistance; }
		glm::vec3 getTarget() const { return m_target; }
		glm::vec3 getUp() const { return m_up; }
		glm::vec3 getRight() const { return m_right; }
		glm::vec3 getWorldUp() const { return m_worldUp; }
		glm::vec3 getWorldRight() const { return m_worldRight; }

	private:
		uint32_t m_width;
		uint32_t m_height;

		float m_aspectRatio;
		float m_fov; // Vertical field of view
		float m_nearPlane, m_farPlane;

		glm::quat m_quaternion; // For rotation

		float m_targetDistance;

		glm::vec3 m_position;
		glm::vec3 m_target;
		glm::vec3 m_up, m_right, m_forward;

		glm::vec3 m_worldUp, m_worldRight;

		glm::mat4 m_projectionMatrix;
	};
}