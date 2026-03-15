#version 330 core
out vec4 FragColor;
in vec2 TexCoords;

uniform vec3 u_camPos;
uniform vec3 u_camFront;
uniform vec3 u_camRight;
uniform vec3 u_camUp;
uniform vec2 u_resolution;
uniform float u_time;
uniform sampler2D u_skybox;

// Constants
const float PI = 3.14159265359;
const float Rs = 2.0; // Schwarzschild Radius for M=1 is 2.0
const float INNER_RADIUS = 6.0;
const float OUTER_RADIUS = 20.0;
const int MAX_STEPS = 1000;
const float STEP_SIZE = 0.1;

// Colors
const vec3 INNER_COLOR = vec3(1.0, 1.0, 0.95);
const vec3 OUTER_COLOR = vec3(1.0, 0.9, 0.6);

// ----------------------------------------------------------------------------
// Noise & Volumetric Functions
// ----------------------------------------------------------------------------
float hash(float n) { return fract(sin(n) * 43758.5453123); }

float noise(vec3 x) {
    vec3 p = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    float n = p.x + p.y * 57.0 + 113.0 * p.z;
    return mix(mix(mix(hash(n + 0.0), hash(n + 1.0), f.x),
                   mix(hash(n + 57.0), hash(n + 58.0), f.x), f.y),
               mix(mix(hash(n + 113.0), hash(n + 114.0), f.x),
                   mix(hash(n + 170.0), hash(n + 171.0), f.x), f.y), f.z);
}

float fbm(vec3 p) {
    float f = 0.0;
    f += 0.5000 * noise(p); p = p * 2.02;
    f += 0.2500 * noise(p); p = p * 2.03;
    f += 0.1250 * noise(p); p = p * 2.01;
    return f;
}

float getDensity(float r, float theta, float phi) {
    if (r < INNER_RADIUS || r > OUTER_RADIUS) return 0.0;
    
    // Vertical distance from equatorial plane (z = r * cos(theta))
    float z = r * cos(theta);
    float thickness = 0.5;
    if (abs(z) > thickness) return 0.0;
    
    // Radial falloff
    float radialFactor = 1.0 - (r - INNER_RADIUS) / (OUTER_RADIUS - INNER_RADIUS);
    radialFactor = pow(radialFactor, 0.5);
    
    // Vertical falloff
    float verticalFactor = exp(-(z*z) / (0.1 * 0.1));
    
    // Noise
    vec3 pos = vec3(r * sin(theta) * cos(phi), r * sin(theta) * sin(phi), r * cos(theta));
    // Animate noise with time? Maybe later.
    float noiseVal = fbm(pos * 2.0); 
    
    return radialFactor * verticalFactor * (0.5 + 0.5 * noiseVal);
}

// ----------------------------------------------------------------------------
// Physics: Schwarzschild Metric & Doppler
// ----------------------------------------------------------------------------

// Calculate Doppler Factor
float getDopplerFactor(float r, float phi, vec3 photonDir) {
    // Orbital velocity v = sqrt(M/r) = sqrt(1.0/r)
    float v_mag = sqrt(1.0 / r);
    if (v_mag >= 0.99) v_mag = 0.99;
    
    vec3 v_dir = vec3(-sin(phi), cos(phi), 0.0);
    vec3 beta = v_dir * v_mag;
    float gamma = 1.0 / sqrt(1.0 - v_mag * v_mag);
    
    // D = 1 / (gamma * (1 + beta . n))
    // photonDir is Ray Direction (Observer -> Source). Flux is Source -> Observer.
    // So n = -photonDir. Formula becomes 1 + beta . photonDir
    float D = 1.0 / (gamma * (1.0 + dot(beta, photonDir)));
    return D;
}

// Get Volumetric Color Sample
vec4 sampleVolumetricColor(float r, float theta, float phi, vec3 rayDir) {
    float density = getDensity(r, theta, phi);
    if (density <= 0.001) return vec4(0.0);

    float t = (r - INNER_RADIUS) / (OUTER_RADIUS - INNER_RADIUS);
    float tempFactor = pow(1.0 - t, 2.0);
    vec3 baseColor = mix(OUTER_COLOR, INNER_COLOR, tempFactor);
    
    float D = getDopplerFactor(r, phi, rayDir);
    float intensityMod = pow(D, 3.5);
    
    vec3 finalColor = baseColor * intensityMod;
    
    // Color shift
    if (D > 1.1) {
        finalColor.b *= 1.2;
        finalColor.r *= 0.8;
    } else if (D < 0.9) {
        finalColor.r *= 1.2;
        finalColor.b *= 0.8;
    }
    
    return vec4(finalColor, density);
}

// Geodesic Acceleration (Schwarzschild Metric)
// pos: (t, r, theta, phi) - We ignore t here since metric is static
// vel: (vt, vr, vtheta, vphi)
vec4 calculateGeodesicAcceleration(vec4 pos, vec4 vel) {
    float r = pos.y;
    float theta = pos.z;
    // float phi = pos.w;
    
    float vr = vel.y;
    float vtheta = vel.z;
    float vphi = vel.w;
    
    float st = sin(theta);
    float ct = cos(theta);
    float r_s = 2.0; // Schwarzschild radius for M=1
    
    float term1 = 1.0 - r_s / r;
    
    // r''
    float acc_r = 0.5 * (r_s / (r*r*term1)) * (vr*vr)
                + r * term1 * (vtheta*vtheta)
                + r * term1 * (st*st) * (vphi*vphi);
                // Note: Time component for null geodesics (photons)
                // For massive particles, there are more terms. 
                // For photons, ds^2 = 0.
                // Actually let's use the full Christoffel symbols derived form
                // acc_r = ... - M/r^2(1-2M/r) (dt/dlambda)^2 ... 
                // But we don't track t.
                // Alternative: Use conserved quantities (E, L) or Hamiltonian.
                // Or just use the simplified effective potential for Ray Tracing.
                
    // Let's stick to the full 4D geodesic equation approach we used in C++ code
    // The C++ code had:
    // accel[1] = -0.5 * deriv[1] * vel[0]*vel[0] + 0.5 * deriv[1] * pow(1.0/metric[1], 2) * vel[1]*vel[1] ...
    
    // Let's reimplement simplified version for GPU to be fast and correct enough for visuals.
    // Actually, simpler: r'' = L^2/r^3 - 3ML^2/r^4 (Effective potential derivative)
    // But that assumes planar orbit. We are 3D.
    
    // Let's assume the C++ code was correct and replicate it?
    // The C++ code used a general metric class. That's heavy for shader.
    // Let's use the standard Schwarzschild Christoffel symbols directly.
    
    // Gamma^r_tt = M(r-2M)/r^3
    // Gamma^r_rr = -M/(r(r-2M))
    // Gamma^r_thth = -(r-2M)
    // Gamma^r_phph = -(r-2M)sin^2th
    // Gamma^t_rt = M/(r(r-2M))
    // Gamma^th_rth = 1/r
    // Gamma^th_phph = -sinth costh
    // Gamma^ph_rph = 1/r
    // Gamma^ph_thph = cot th
    
    // We need vt (vel.x). For photon, metric ds^2 = 0.
    // -(1-2M/r)vt^2 + (1-2M/r)^-1 vr^2 + r^2 vth^2 + r^2 sin^2th vph^2 = 0
    // vt^2 = ( (1-2M/r)^-1 vr^2 + r^2 vth^2 + r^2 sin^2th vph^2 ) / (1-2M/r)
    // So we can compute vt from the others.
    
    float vt_sq = ( (1.0/term1)*vr*vr + r*r*vtheta*vtheta + r*r*st*st*vphi*vphi ) / term1;
    float vt = sqrt(vt_sq);
    
    float M = 1.0;
    
    // r acceleration
    float ar = - (M*(r-2.0*M)/(r*r*r)) * vt*vt
               + (M/(r*(r-2.0*M))) * vr*vr
               + (r-2.0*M) * vtheta*vtheta
               + (r-2.0*M)*st*st * vphi*vphi;
               
    // theta acceleration
    float atheta = - (2.0/r) * vr*vtheta
                   + st*ct * vphi*vphi;
                   
    // phi acceleration
    float aphi = - (2.0/r) * vr*vphi
                 - 2.0*(ct/st) * vtheta*vphi;
                 
    return vec4(0.0, ar, atheta, aphi);
}

// ----------------------------------------------------------------------------
// Main
// ----------------------------------------------------------------------------
void main() {
    // 1. Ray Generation
    vec2 uv = TexCoords * 2.0 - 1.0; // [-1, 1]
    // Adjust aspect ratio handled by u_resolution or pre-multiplied in main?
    // Let's use u_resolution
    float aspect = u_resolution.x / u_resolution.y;
    uv.x *= aspect;
    
    vec3 rayDir = normalize(u_camFront + u_camRight * uv.x + u_camUp * uv.y);
    
    // 2. Map to Physics Coordinates (Spherical)
    vec3 posGL = u_camPos;
    // Mapping: x_phys = x_gl, y_phys = z_gl, z_phys = y_gl
    float px = posGL.x;
    float py = posGL.z;
    float pz = posGL.y;
    
    float pr = length(vec3(px, py, pz));
    float ptheta = acos(clamp(pz / pr, -1.0, 1.0));
    float pphi = atan(py, px); // atan(y, x) -> [-PI, PI]
    if (pphi < 0.0) pphi += 2.0 * PI;
    
    vec4 pos = vec4(0.0, pr, ptheta, pphi);
    
    // Velocity Mapping
    // rayDir is (vx, vy, vz) in OpenGL
    // Map to Physics Cartesian: vx_p = vx, vy_p = vz, vz_p = vy
    float vx = rayDir.x;
    float vy = rayDir.z;
    float vz = rayDir.y;
    
    float st = sin(ptheta); float ct = cos(ptheta);
    float sp = sin(pphi);   float cp = cos(pphi);
    
    // Project Cartesian velocity to Spherical Basis
    float vr = vx*st*cp + vy*st*sp + vz*ct;
    float vtheta = (vx*ct*cp + vy*ct*sp - vz*st) / pr;
    float vphi = (-vx*sp + vy*cp) / (pr*st);
    
    vec4 vel = vec4(1.0, vr, vtheta, vphi); // vel.x (vt) will be recalculated in acceleration
    
    // 3. Ray Marching Loop
    vec3 accumColor = vec3(0.0);
    float accumAlpha = 0.0;
    
    for(int i=0; i<MAX_STEPS; i++) {
        vec4 oldPos = pos;
        
        // Check Horizon
        if (pos.y < Rs * 1.05) {
            accumColor += vec3(0.0) * (1.0 - accumAlpha); // Black hole
            accumAlpha = 1.0;
            break;
        }
        
        // Escape condition (Increase from 30.0 to 100.0 to fix "growing black hole" when moving back)
        if (pos.y > 100.0) {
            // Skybox sampling
            // Convert spherical (theta, phi) to UV
            // theta [0, PI] -> v [0, 1]
            // phi [0, 2PI] -> u [0, 1]
            float u = pos.w / (2.0 * PI);
            float v = pos.z / PI;
            vec3 skyColor = texture(u_skybox, vec2(u, v)).rgb;
            // Dim background for "Deep Space" look
            skyColor *= 0.1; 
            accumColor += skyColor * (1.0 - accumAlpha);
            accumAlpha = 1.0;
            break;
        }
        
        // Integration (Euler for speed? Or RK4?)
        // RK4 is expensive in shader loop (4 metric evals per step).
        // Let's try Euler first, if unstable, upgrade to Midpoint or RK4.
        // Actually, for visual ray tracing, Velocity Verlet or Leapfrog is often good.
        // But let's stick to simple Euler for now to see performance.
        // pos += vel * dt; vel += acc * dt;
        
        // To be safe, let's use RK2 (Midpoint)
        // Adaptive Step Size: Increase step size as we get further from the black hole
        // r < 10: step = 0.1
        // r > 10: step increases linearly
        float h = STEP_SIZE * (1.0 + max(0.0, pos.y - 10.0) * 0.1);
        
        vec4 k1_v = calculateGeodesicAcceleration(pos, vel);
        vec4 k1_p = vel;
        
        vec4 pos2 = pos + k1_p * (h * 0.5);
        vec4 vel2 = vel + k1_v * (h * 0.5);
        
        vec4 k2_v = calculateGeodesicAcceleration(pos2, vel2);
        vec4 k2_p = vel2;
        
        // Update
        pos += k2_p * h;
        vel += k2_v * h;
        
        // Volumetric Integration
        // Get Cartesian position for current step
        // We need Cartesian for noise continuity
        // Actually we can just use spherical for density check
        
        // To calculate segment length, we need metric distance or approx Euclidean
        // Euclidean approximation:
        // Convert oldPos and pos to Cartesian
        // But that's expensive trig.
        // Approx ds = h (since vel is normalized to photon path? Wait, proper time is 0)
        // For photon, affine parameter lambda. 
        // Let's approximate spatial distance traveled as length(vel_spatial) * h ?
        // But vel components change.
        // Let's just use h (step size) as a proxy for optical depth step?
        // Better: use proper distance approx: sqrt(dr^2 + r^2 dth^2 + ...)
        
        float dr = pos.y - oldPos.y;
        float dth = pos.z - oldPos.z;
        float dph = pos.w - oldPos.w;
        float r_avg = (pos.y + oldPos.y) * 0.5;
        float ds = sqrt(dr*dr + r_avg*r_avg*(dth*dth + sin(pos.z)*sin(pos.z)*dph*dph));
        
        // Ray Dir for Doppler
        // We need local Cartesian direction.
        // We have local spherical velocity 'vel'.
        // We can convert 'vel' back to Cartesian to get 'rayDir' at this point.
        // v_x = v_r sinT cosP + v_th cosT cosP - v_ph sinP
        // ...
        // This is needed for Doppler.
        float curr_st = sin(pos.z); float curr_ct = cos(pos.z);
        float curr_sp = sin(pos.w); float curr_cp = cos(pos.w);
        
        vec3 localRayDir;
        localRayDir.x = vel.y*curr_st*curr_cp + vel.z*curr_ct*curr_cp - vel.w*curr_sp; // Wait, vel.w is v_phi.
        // Note: Basis vector p_hat has magnitude r*sin(theta). 
        // My vel.w is d(phi)/d(lambda). 
        // Physical component v_phi_hat = r sin(theta) * vel.w
        // The basis transformation used above assumed vel components were physical orthonormal components?
        // Let's check calculateGeodesicAcceleration inputs.
        // The geodesic equation works with coordinate derivatives (d r / d lambda).
        // My vel vector contains coordinate derivatives.
        // But my basis projection at start assumed normalized direction vector?
        
        // RE-EVALUATE VELOCITY INIT:
        // OpenGL RayDir is normalized direction vector (Physical).
        // I converted it to v_r, v_theta, v_phi using projection.
        // These are PHYSICAL components (orthonormal basis).
        // But Geodesic Eq needs COORDINATE components (dr/dl, dth/dl, dph/dl).
        // v_r_coord = v_r_phys
        // v_th_coord = v_th_phys / r
        // v_ph_coord = v_ph_phys / (r sin th)
        
        // I DID THIS IN INIT:
        // float vtheta = (...) / pr;
        // float vphi = (...) / (pr*st);
        // So 'vel' contains COORDINATE derivatives. Correct.
        
        // So for Doppler (which needs Physical Direction), I need to convert back.
        float phys_vr = vel.y;
        float phys_vth = vel.z * pos.y;
        float phys_vph = vel.w * pos.y * curr_st;
        
        localRayDir.x = phys_vr*curr_st*curr_cp + phys_vth*curr_ct*curr_cp - phys_vph*curr_sp;
        localRayDir.y = phys_vr*curr_ct - phys_vth*curr_st; // Z_phys -> Y_gl
        localRayDir.z = phys_vr*curr_st*curr_sp + phys_vth*curr_ct*curr_sp + phys_vph*curr_cp; // Y_phys -> Z_gl
        // Wait, my mapping is x->x, y->z, z->y.
        // x = r sinT cosP
        // y = r sinT sinP
        // z = r cosT
        
        // GL X = Phys X
        // GL Y = Phys Z
        // GL Z = Phys Y
        
        // Re-calculate localRayDir in Physics Cartesian (x,y,z)
        vec3 physDir;
        physDir.x = phys_vr*curr_st*curr_cp + phys_vth*curr_ct*curr_cp - phys_vph*curr_sp;
        physDir.y = phys_vr*curr_st*curr_sp + phys_vth*curr_ct*curr_sp + phys_vph*curr_cp;
        physDir.z = phys_vr*curr_ct - phys_vth*curr_st;
        
        // Sample Color
        vec4 volSample = sampleVolumetricColor(pos.y, pos.z, pos.w, normalize(physDir));
        
        if (volSample.a > 0.001) {
            float stepAlpha = volSample.a * ds * 0.5;
            if (stepAlpha > 1.0) stepAlpha = 1.0;
            
            accumColor += volSample.rgb * stepAlpha * (1.0 - accumAlpha);
            accumAlpha += stepAlpha * (1.0 - accumAlpha);
            
            if (accumAlpha >= 0.99) break;
        }
    }
    
    FragColor = vec4(accumColor, 1.0);
}
