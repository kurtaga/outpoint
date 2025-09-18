//#pragma once
//
//#include "core/CameraController.hpp"
//
//namespace core
//{
//	class FlyCameraController : public CameraController
//	{
//	public:
//        FlyCameraController(float speed, float sensitivity);
//
//		void update(Camera& camera, const InputState& input, float deltaTime) override;
//
//    private:
//        float speed_;
//        float sensitivity_;
//        float yaw_ = 0.0f;
//        float pitch_ = 0.0f;
//
//        double lastPointerX_ = 0.0;
//        double lastPointerY_ = 0.0;
//
//        bool rotating_ = false;
//	};
//}