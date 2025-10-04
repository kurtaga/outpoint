#include "core/Frustum.hpp"

#include <glm/glm.hpp>

#include "core/Plane.hpp"

namespace core
{
    // Constructs a frustum from view-projection matrix. The 6 planes are
    // extracted from the rows and columns of the matrix
    Frustum Frustum::fromViewProjection(const glm::mat4& viewProjection)
    {
        const glm::mat4& vp = viewProjection; // renaming for readability

        Frustum frustum{};

        // Left plane
        frustum.planes_[0] = Plane(
            glm::vec3(vp[0][3] + vp[0][0], vp[1][3] + vp[1][0], vp[2][3] + vp[2][0]),
            vp[3][3] + vp[3][0]
        ); 
        // Right plane
        frustum.planes_[1] = Plane(
            glm::vec3(vp[0][3] - vp[0][0], vp[1][3] - vp[1][0], vp[2][3] - vp[2][0]),
            vp[3][3] - vp[3][0]
        );
        // Bottom plane
        frustum.planes_[2] = Plane(
            glm::vec3(vp[0][3] + vp[0][1], vp[1][3] + vp[1][1], vp[2][3] + vp[2][1]),
            vp[3][3] + vp[3][1]
        );
        // Top plane
        frustum.planes_[3] = Plane(
            glm::vec3(vp[0][3] - vp[0][1], vp[1][3] - vp[1][1], vp[2][3] - vp[2][1]),
            vp[3][3] - vp[3][1]
        );
        // Near plane
        frustum.planes_[4] = Plane(
            glm::vec3(vp[0][3] + vp[0][2], vp[1][3] + vp[1][2], vp[2][3] + vp[2][2]),
            vp[3][3] + vp[3][2]
        );
        // Far plane
        frustum.planes_[5] = Plane(
            glm::vec3(vp[0][3] - vp[0][2], vp[1][3] - vp[1][2], vp[2][3] - vp[2][2]),
            vp[3][3] - vp[3][2]
        );


        return frustum;
    }

    FrustumIntersection Frustum::classify(const AABB& bbox) const
    {
        bool intersects = false;
      
        // Loop through all 6 planes
        for (const auto& plane : planes_)
        {
            // NOTE: I think this method is a variant of 
            // the Separating Axis Theorem (SAT)

            const glm::vec3& normal = plane.normal(); // already normalized

            // Pick the point (one of two in AABB) most positive for this plane.
            // Positive direction of the plane is where the normal of 
            // the plane is facing. The normal is facing towards inside of the 
            // frustum (what is visible)
            glm::vec3 positive;
            positive.x = (normal.x >= 0) ? bbox.max.x : bbox.min.x;
            positive.y = (normal.y >= 0) ? bbox.max.y : bbox.min.y;
            positive.z = (normal.z >= 0) ? bbox.max.z : bbox.min.z;

            // If the most positive point is still negative (outside of what is visible)
            // that means the whole box is outside
            if (plane.signedDistanceToPoint(positive) < 0)
            {
                return FrustumIntersection::Outside; // whole box is outside, stop
            }

            glm::vec3 negative;
            negative.x = (normal.x >= 0) ? bbox.min.x : bbox.max.x;
            negative.y = (normal.y >= 0) ? bbox.min.y : bbox.max.y;
            negative.z = (normal.z >= 0) ? bbox.min.z : bbox.max.z;

            // If only the negative point is on the outside of the current plane,
            // at best the box is intersecting the frustum
            if (plane.signedDistanceToPoint(negative) < 0)
            {
                intersects = true; // continue, as it might be outside in another plane
            }
        }

        
        if (intersects)
        {
            return FrustumIntersection::Intersecting; // atleast one point was negative
        }
        else
        {
            return FrustumIntersection::Inside; // no point was negative
        }
    }
}