#ifndef ACCRETION_DISK_H
#define ACCRETION_DISK_H

#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

/**
 * Accretion Disk
 * 
 * Defines geometry and material properties of the accretion disk.
 * Assumes disk lies on the equatorial plane (theta = PI/2, z = 0).
 */
class AccretionDisk
{
public:
    float innerRadius; // Inner radius (typically >= 3 * Rs for stable orbit)
    float outerRadius; // Outer radius
    
    // Temperature color mapping parameters (simplified blackbody radiation)
    glm::vec3 innerColor; // Inner color (Hot, Blue-White)
    glm::vec3 outerColor; // Outer color (Cool, Red-Orange)

    AccretionDisk(float innerR = 6.0f, float outerR = 20.0f) 
        : innerRadius(innerR), outerRadius(outerR),
          innerColor(1.0f, 1.0f, 0.95f), // Pale White-Yellow
          outerColor(1.0f, 0.9f, 0.6f)   // Pale Yellow
    {
    }

    // Simple pseudo-random hash function for noise
    float hash(float n) const {
        return glm::fract(sin(n) * 43758.5453123f);
    }

    // 3D Noise function (Value Noise)
    float noise(glm::vec3 x) const {
        glm::vec3 p = floor(x);
        glm::vec3 f = fract(x);
        f = f * f * (3.0f - 2.0f * f);
        float n = p.x + p.y * 57.0f + 113.0f * p.z;
        return glm::mix(glm::mix(glm::mix(hash(n + 0.0f), hash(n + 1.0f), f.x),
                                 glm::mix(hash(n + 57.0f), hash(n + 58.0f), f.x), f.y),
                        glm::mix(glm::mix(hash(n + 113.0f), hash(n + 114.0f), f.x),
                                 glm::mix(hash(n + 170.0f), hash(n + 171.0f), f.x), f.y), f.z);
    }

    // Fractional Brownian Motion
    float fbm(glm::vec3 p) const {
        float f = 0.0f;
        f += 0.5000f * noise(p); p = p * 2.02f;
        f += 0.2500f * noise(p); p = p * 2.03f;
        f += 0.1250f * noise(p); p = p * 2.01f;
        return f;
    }

    /**
     * Get Volumetric Density at a position
     * @param r Spherical radius
     * @param theta Spherical theta
     * @param phi Spherical phi
     * @return density [0, 1]
     */
    float getDensity(float r, float theta, float phi) const {
        if (r < innerRadius || r > outerRadius) return 0.0f;
        
        // Calculate vertical distance from equatorial plane (z = r * cos(theta))
        // We define disk thickness
        float z = r * cos(theta);
        float thickness = 0.5f; // Half-thickness
        
        if (fabs(z) > thickness) return 0.0f;
        
        // Base density based on radius (denser inside)
        float radialFactor = 1.0f - (r - innerRadius) / (outerRadius - innerRadius);
        radialFactor = pow(radialFactor, 0.5f);
        
        // Vertical falloff (Gaussian-ish)
        float verticalFactor = exp(-(z*z) / (0.1f * 0.1f));
        
        // Noise
        // Convert spherical to cartesian for noise lookup to avoid seams
        glm::vec3 pos(r * sin(theta) * cos(phi), r * sin(theta) * sin(phi), r * cos(theta));
        float noiseVal = fbm(pos * 2.0f + glm::vec3(0.0f, 0.0f, 0.0f)); // Animated offset could be added here
        
        return radialFactor * verticalFactor * (0.5f + 0.5f * noiseVal);
    }

    /**
     * Calculate Relativistic Doppler Factor
     * @param r Radius
     * @param phi Azimuthal angle
     * @param photonDir Photon direction vector (Cartesian x,y,z, normalized)
     * @return Doppler factor D
     */
    float getDopplerFactor(float r, float phi, glm::vec3 photonDir) const {
        // Orbital velocity (approximate Newtonian/Schwarzschild hybrid)
        // v = sqrt(M/r) in geometric units (M=1)
        // Direction is (-sin(phi), cos(phi), 0)
        float v_mag = sqrt(1.0f / r); 
        if (v_mag >= 1.0f) v_mag = 0.99f; // Clamp to < c

        glm::vec3 v_dir(-sin(phi), cos(phi), 0.0f);
        
        // Beta vector
        glm::vec3 beta = v_dir * v_mag;
        
        // Lorentz factor gamma = 1 / sqrt(1 - v^2)
        float gamma = 1.0f / sqrt(1.0f - v_mag * v_mag);
        
        // Doppler factor D = 1 / (gamma * (1 - beta . n))
        // Note: photonDir is the direction the photon is TRAVELING.
        // If we are ray tracing BACKWARDS from camera, the ray direction is opposite to photon direction.
        // However, standard formula assumes 'n' is direction from source to observer.
        // Let's assume photonDir passed here is the Ray Direction (Observer -> Source).
        // Then Photon Flux direction is -photonDir.
        // So n = -photonDir.
        // D = 1 / (gamma * (1 - beta . (-photonDir))) = 1 / (gamma * (1 + beta . photonDir))
        
        float dotVal = glm::dot(beta, photonDir);
        float D = 1.0f / (gamma * (1.0f + dotVal));
        
        return D;
    }

    /**
     * Get disk color with Volumetric and Doppler effects
     */
    glm::vec4 sampleVolumetricColor(float r, float theta, float phi, glm::vec3 rayDir) const
    {
        float density = getDensity(r, theta, phi);
        if (density <= 0.001f) return glm::vec4(0.0f);

        // Base Color
        float t = (r - innerRadius) / (outerRadius - innerRadius);
        float tempFactor = pow(1.0f - t, 2.0f);
        glm::vec3 baseColor = glm::mix(outerColor, innerColor, tempFactor);
        
        // Apply Doppler Beaming
        // Intensity I = I_0 * D^4 (bolometric) or D^3 (specific intensity)
        // We also shift color (blueshift = hotter/bluer, redshift = cooler/redder)
        float D = getDopplerFactor(r, phi, rayDir);
        
        // Intensity modulation
        float intensityMod = pow(D, 3.5f); // 3-4 range
        
        // Color shift (heuristic)
        // If D > 1 (Blueshift), shift towards blue/white
        // If D < 1 (Redshift), shift towards red/dim
        glm::vec3 finalColor = baseColor * intensityMod;
        
        // Simple hue shift approximation
        if (D > 1.1f) {
            finalColor.b *= 1.2f; // More blue
            finalColor.r *= 0.8f;
        } else if (D < 0.9f) {
            finalColor.r *= 1.2f; // More red
            finalColor.b *= 0.8f;
        }

        return glm::vec4(finalColor, density);
    }

    /**
     * Legacy Intersection Check (kept for compatibility or hybrid)
     */
    bool checkIntersection(const glm::vec3& prevPos, const glm::vec3& currPos, float& intersectR) const
    {
        float prevTheta = prevPos.y; 
        float currTheta = currPos.y;
        const float PI_HALF = 1.57079632679f;

        if ((prevTheta < PI_HALF && currTheta >= PI_HALF) || 
            (prevTheta > PI_HALF && currTheta <= PI_HALF))
        {
            float t = (PI_HALF - prevTheta) / (currTheta - prevTheta);
            intersectR = prevPos.x + (currPos.x - prevPos.x) * t;

            if (intersectR >= innerRadius && intersectR <= outerRadius)
                return true;
        }
        return false;
    }
};

#endif
