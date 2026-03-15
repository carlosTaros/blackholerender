#ifndef SCHWARZSCHILD_METRIC_H
#define SCHWARZSCHILD_METRIC_H

#include "ISpacetimeMetric.h"
#include <glm/glm.hpp>
#include <cmath>

/**
 * Schwarzschild Metric
 * 
 * Describes static, uncharged, spherically symmetric black hole spacetime.
 * 
 * Geometric units (G=c=1), Mass M.
 * ds^2 = -(1 - Rs/r)dt^2 + (1 - Rs/r)^-1 dr^2 + r^2 dtheta^2 + r^2 sin^2(theta) dphi^2
 * Where Rs = 2M is Schwarzschild radius.
 */
class SchwarzschildMetric : public ISpacetimeMetric
{
private:
    float mass;
    float rs; // Schwarzschild Radius: 2 * G * M / c^2 (in geometric units: 2 * M)

public:
    SchwarzschildMetric(float m = 1.0f) : mass(m), rs(2.0f * m) {}

    // Set mass
    void setMass(float m) {
        mass = m;
        rs = 2.0f * m;
    }
    
    float getMass() const { return mass; }

    // Get Event Horizon Radius (Rs)
    virtual float getEventHorizonRadius() const override {
        return rs;
    }

    /**
     * Calculate Geodesic Equation
     * du^mu / dtau = -Gamma^mu_alpha_beta * u^alpha * u^beta
     * 
     * Using spherical coordinates (t, r, theta, phi)
     * 
     * @param position (t, r, theta, phi)
     * @param velocity (ut, ur, utheta, uphi)
     * @return glm::vec4 (dut/dtau, dur/dtau, dutheta/dtau, duphi/dtau)
     */
    virtual glm::vec4 calculateGeodesicAcceleration(const glm::vec4& position, const glm::vec4& velocity) const override {
        float r = position.y;
        float theta = position.z;
        
        float ut = velocity.x;
        float ur = velocity.y;
        float utheta = velocity.z;
        float uphi = velocity.w;

        // Avoid division by zero
        if (r < 1e-6f) r = 1e-6f;
        float r2 = r * r;
        float sinTheta = sin(theta);
        float cosTheta = cos(theta);
        float factor = 1.0f - rs / r;
        
        // Prevent division by zero near horizon
        if (fabs(factor) < 1e-4f) {
            factor = (factor >= 0 ? 1e-4f : -1e-4f);
        }
        
        // Christoffel symbols logic derived from Schwarzschild metric
        
        // du^t / dtau
        // Gamma^t_tr = Gamma^t_rt = (Rs / (2r^2)) / (1 - Rs/r)
        float Gamma_t_tr = (rs / (2.0f * r2)) / factor;
        float dut = -2.0f * Gamma_t_tr * ut * ur;

        // du^r / dtau
        // Gamma^r_tt = (Rs/2r^2)(1-Rs/r)
        // Gamma^r_rr = -(Rs/2r^2)/(1-Rs/r)
        // Gamma^r_thth = -r(1-Rs/r)
        // Gamma^r_phph = -r(1-Rs/r)sin^2(theta)
        float Gamma_r_tt = (rs / (2.0f * r2)) * factor;
        float Gamma_r_rr = -(rs / (2.0f * r2)) / factor;
        float Gamma_r_thth = -r * factor;
        float Gamma_r_phph = -r * factor * sinTheta * sinTheta;

        float dur = -(Gamma_r_tt * ut * ut + Gamma_r_rr * ur * ur + Gamma_r_thth * utheta * utheta + Gamma_r_phph * uphi * uphi);

        // du^theta / dtau
        // Gamma^th_rth = 1/r
        // Gamma^th_phph = -sin(theta)cos(theta)
        float dutheta = -((2.0f / r) * ur * utheta - sinTheta * cosTheta * uphi * uphi);

        // du^phi / dtau
        // Gamma^ph_rph = 1/r
        // Gamma^ph_thph = cot(theta)
        float cotTheta = cosTheta / (sinTheta + 1e-6f); // avoid div zero
        float duphi = -((2.0f / r) * ur * uphi + 2.0f * cotTheta * utheta * uphi);

        return glm::vec4(dut, dur, dutheta, duphi);
    }
};

#endif
