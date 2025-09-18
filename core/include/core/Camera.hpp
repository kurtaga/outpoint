#pragma once
//
//#include <iostream>
//#include <cstdint>
//#include <utility>
//
//#define GLM_ENABLE_EXPERIMENTAL
//#include <glm/glm.hpp>
//#include <glm/gtx/string_cast.hpp>
//
namespace core
{
	struct CameraState {
		glm::mat4 view;           // 64B
		glm::mat4 proj;           // 64B
		glm::mat4 viewProjection; // 64B
		glm::vec2 focal;          // 8B
		glm::vec2 viewport;       // 8B
		alignas(16) glm::vec3 position;

		CameraState() = default;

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
}
//
//	class Camera
//	{
//	public:
//		Camera(uint32_t width, uint32_t height, float fov, float nearPlane, float farPlane,
//			glm::vec3 position, glm::quat orientation);
//
//		~Camera() = default;
//
//		void resize(uint32_t width, uint32_t height);
//
//		void update();
//
//		// Seterrs
//		void position(const glm::vec3& position) { position_ = position; }
//		void orientation(const glm::quat& orientation) { orientation_ = orientation; }
//
//		// Accessors
//		glm::mat4 viewMatrix() const;
//		glm::mat4 inverseViewMatrix() const;
//		glm::mat4 projectionMatrix() const { return projectionMatrix_; }
//		glm::mat4 projectionViewMatrix() const { return projectionMatrix_ * viewMatrix(); }
//		std::pair<float, float> focal() const;
//
//		// Getters
//		uint32_t width() const { return width_; }
//		uint32_t height() const { return height_; }
//		glm::vec3 position() const { return position_; }
//		glm::quat orientation() const { return orientation_; }
//		glm::vec3 forward() const { return forward_; }
//		glm::vec3 right() const { return right_; }
//		glm::vec3 up() const { return up_; }
//
//	private:
//		uint32_t width_;
//		uint32_t height_;
//
//		float aspectRatio_;
//		float fov_; // Vertical field of view
//		float nearPlane_;
//		float farPlane_;
//
//		glm::vec3 position_;
//		glm::quat orientation_;
//
//		glm::mat4 projectionMatrix_;
//
//		// Derived
//		glm::vec3 forward_;
//		glm::vec3 up_;
//		glm::vec3 right_;
//	};
//}