#ifndef RAY_TRACER_H
#define RAY_TRACER_H

#include "../physics/ISpacetimeMetric.h"
#include "../scene/AccretionDisk.h"
#include <glm/glm.hpp>
#include <vector>
#include <cmath>
#include <algorithm>

/**
 * Ray Tracer
 * 
 * Simulates photon movement in curved spacetime.
 * Uses RK4 (Runge-Kutta 4th Order) integrator to solve geodesic equations.
 */
class RayTracer
{
private:
    ISpacetimeMetric* metric;
    AccretionDisk* disk;
    float stepSize;
    int maxSteps;
    
    // Background texture data
    unsigned char* bgData;
    int bgWidth, bgHeight, bgChannels;

public:
    // Increase max steps significantly and step size slightly
    RayTracer(ISpacetimeMetric* m, AccretionDisk* d, float dt = 0.2f, int steps = 1000)
        : metric(m), disk(d), stepSize(dt), maxSteps(steps), bgData(nullptr), bgWidth(0), bgHeight(0), bgChannels(0) {}

    void setBackground(unsigned char* data, int width, int height, int channels)
    {
        bgData = data;
        bgWidth = width;
        bgHeight = height;
        bgChannels = channels;
    }

    glm::vec3 sampleBackground(float theta, float phi)
    {
        if (!bgData) return glm::vec3(0.05f, 0.05f, 0.1f); // Default color

        // Map spherical coordinates to UV
        float u = phi / (2.0f * 3.14159265359f);
        float v = theta / 3.14159265359f;
        
        // Simple tiling/wrapping
        u = u - floor(u);
        v = v - floor(v);
        
        int x = static_cast<int>(u * bgWidth) % bgWidth;
        int y = static_cast<int>(v * bgHeight) % bgHeight;
        
        // Ensure within bounds
        if(x < 0) x += bgWidth;
        if(y < 0) y += bgHeight;
        
        int index = (y * bgWidth + x) * bgChannels;
        float r = bgData[index] / 255.0f;
        float g = bgData[index + 1] / 255.0f;
        float b = bgData[index + 2] / 255.0f;
        
        return glm::vec3(r, g, b);
    }

    /**
     * Trace a single ray
     */
    glm::vec4 traceRay(glm::vec4 position, glm::vec4 velocity)
    {
        glm::vec4 currentColor(0.0f); // Accumulated color
        float currentAlpha = 0.0f;    // Accumulated opacity
        
        float horizonRadius = metric->getEventHorizonRadius();

        // Validate initial state
        if (std::isnan(position.y) || std::isnan(velocity.y)) {
            return glm::vec4(1.0f, 0.0f, 1.0f, 1.0f); // Magenta for NaN input
        }

        for (int i = 0; i < maxSteps; i++)
        {
            // Record previous position for intersection test
            glm::vec3 prevSpatialPos(position.y, position.z, position.w);
            float currentR = position.y;

            // 1. Check if fallen into event horizon (Pre-check to avoid singularity in RK4)
            if (currentR <= horizonRadius * 1.05f) // Increased margin
            {
                return glm::vec4(glm::vec3(currentColor), 1.0f); // Return accumulated color against black hole
            }

            // RK4 integration step
            performRK4Step(position, velocity);
            
            // Get current spatial position
            glm::vec3 currSpatialPos(position.y, position.z, position.w);
            float r = position.y;

            if (std::isnan(r)) {
                return glm::vec4(1.0f, 1.0f, 0.0f, 1.0f); // Yellow for NaN calculation
            }

            // 2. Volumetric Integration Step
            // Calculate step distance (approximate Euclidean distance in 3D embedding)
            // Simplified: dr^2 + r^2 dtheta^2 + r^2 sin^2theta dphi^2
            // Or just use the step size parameter 'stepSize' as proper time delta, converted to spatial distance?
            // Let's use simple distance between points in spherical coords converted to cartesian
            // Or just use the metric proper distance?
            // For visualization, simple approximation is fine.
            
            // Convert spherical to cartesian to get distance
            auto toCart = [](glm::vec3 p) {
                return glm::vec3(p.x * sin(p.y) * cos(p.z), p.x * sin(p.y) * sin(p.z), p.x * cos(p.y));
            };
            float segmentLength = glm::distance(toCart(prevSpatialPos), toCart(currSpatialPos));
            
            // We need the local ray direction for Doppler
            // Ray direction (Observer -> Source) in Cartesian
            glm::vec3 rayDir = glm::normalize(toCart(currSpatialPos) - toCart(prevSpatialPos));

            // Sample Volumetric Disk
            glm::vec4 volSample = disk->sampleVolumetricColor(currSpatialPos.x, currSpatialPos.y, currSpatialPos.z, rayDir);
            float density = volSample.a;
            
            if (density > 0.001f) {
                // Accumulate
                // Simple alpha blending: src over dst?
                // Actually we are tracing backwards (Camera -> Object).
                // So we accumulate: color = color + (1 - alpha) * sampleColor * sampleAlpha
                
                // Effective alpha for this segment
                float stepAlpha = density * segmentLength * 0.5f; // Scaling factor for density
                if (stepAlpha > 1.0f) stepAlpha = 1.0f;
                
                glm::vec3 emission = glm::vec3(volSample);
                
                // Front-to-back compositing
                currentColor += glm::vec4(emission * stepAlpha * (1.0f - currentAlpha), 0.0f);
                currentAlpha += stepAlpha * (1.0f - currentAlpha);
                
                if (currentAlpha >= 0.99f) {
                    return glm::vec4(glm::vec3(currentColor), 1.0f);
                }
            }

            // 3. Check if escaped to infinity
            if (r > 30.0f) 
            {
                glm::vec3 skyColor = sampleBackground(position.z, position.w);
                glm::vec3 finalColor = glm::vec3(currentColor) + skyColor * (1.0f - currentAlpha);
                return glm::vec4(finalColor, 1.0f);
            }
        }

        // Return a debug color instead of black if steps ran out
        float finalR = position.y;
        if (finalR < horizonRadius * 2.0f) return glm::vec4(0.5f, 0.0f, 0.0f, 1.0f); // Dark Red: Trapped near horizon
        if (finalR > 20.0f) return glm::vec4(0.0f, 0.5f, 0.0f, 1.0f); // Dark Green: Almost escaped
        
        return glm::vec4(0.0f, 0.0f, 0.2f, 1.0f); // Dark Blue: Stuck in middle
    }

private:
    /**
     * Perform single RK4 step
     */
    void performRK4Step(glm::vec4& pos, glm::vec4& vel)
    {
        float h = stepSize;

        // k1
        glm::vec4 k1_v = metric->calculateGeodesicAcceleration(pos, vel);
        glm::vec4 k1_p = vel;

        // k2
        glm::vec4 pos2 = pos + k1_p * (h * 0.5f);
        glm::vec4 vel2 = vel + k1_v * (h * 0.5f);
        glm::vec4 k2_v = metric->calculateGeodesicAcceleration(pos2, vel2);
        glm::vec4 k2_p = vel2;

        // k3
        glm::vec4 pos3 = pos + k2_p * (h * 0.5f);
        glm::vec4 vel3 = vel + k2_v * (h * 0.5f);
        glm::vec4 k3_v = metric->calculateGeodesicAcceleration(pos3, vel3);
        glm::vec4 k3_p = vel3;

        // k4
        glm::vec4 pos4 = pos + k3_p * h;
        glm::vec4 vel4 = vel + k3_v * h;
        glm::vec4 k4_v = metric->calculateGeodesicAcceleration(pos4, vel4);
        glm::vec4 k4_p = vel4;

        // Combine
        vel += (k1_v + k2_v * 2.0f + k3_v * 2.0f + k4_v) * (h / 6.0f);
        pos += (k1_p + k2_p * 2.0f + k3_p * 2.0f + k4_p) * (h / 6.0f);
    }
};

#endif
