#ifndef I_SPACETIME_METRIC_H
#define I_SPACETIME_METRIC_H

#include <glm/glm.hpp>

/**
 * Interface for Spacetime Metric
 * 
 * Defines interface for calculating metric tensor, Christoffel symbols, 
 * and geodesic equations in 4D spacetime.
 * All physical quantities typically use geometric units (G=c=1).
 */
class ISpacetimeMetric
{
public:
    virtual ~ISpacetimeMetric() = default;

    /**
     * Calculate Geodesic Acceleration (du^mu/dtau)
     * 
     * Instead of returning the full Christoffel symbols (4x4x4), we directly
     * return the acceleration term for the geodesic equation.
     * 
     * @param position 4D position
     * @param velocity 4D velocity (u^mu = dx^mu/dtau)
     * @return glm::vec4 4D acceleration (du^mu/dtau)
     */
    virtual glm::vec4 calculateGeodesicAcceleration(const glm::vec4& position, const glm::vec4& velocity) const = 0;
    
    /**
     * Get Event Horizon Radius
     * Used for intersection testing during ray tracing.
     */
    virtual float getEventHorizonRadius() const = 0;
};

#endif
