// Death Craft player physics.
// Independent C++ implementation informed by common voxel-physics techniques.
// Coordinates use block units; the player's position is at the center of the feet.

    static constexpr float PHYSICS_HALF_WIDTH = 0.30f;
    static constexpr float PHYSICS_PLAYER_HEIGHT = 1.80f;
    static constexpr float PHYSICS_EPSILON = 0.0001f;
    static constexpr float PHYSICS_STEP_HEIGHT = 0.60f;

    // Checks the player's full axis-aligned body against solid voxel blocks.
    bool physicsCollidesAt(float x, float feetY, float z) {
        const int minX = (int)std::floor(x - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxX = (int)std::floor(x + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        const int minY = (int)std::floor(feetY + PHYSICS_EPSILON);
        const int maxY =
            (int)std::floor(feetY + PHYSICS_PLAYER_HEIGHT - PHYSICS_EPSILON);
        const int minZ = (int)std::floor(z - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxZ = (int)std::floor(z + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);

        for (int by = minY; by <= maxY; ++by)
            for (int bz = minZ; bz <= maxZ; ++bz)
                for (int bx = minX; bx <= maxX; ++bx)
                    if (solid(bx, by, bz))
                        return true;
        return false;
    }

    // Tests support beneath the complete player footprint.
    bool physicsHasSupport() {
        return physicsCollidesAt(px, feet - 0.055f, pz);
    }

    // Finds a nearby block top that can be reached by the player's step height.
    float physicsStepTarget(float x, float z) {
        const int minX = (int)std::floor(x - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxX = (int)std::floor(x + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        const int minZ = (int)std::floor(z - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxZ = (int)std::floor(z + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        const int minY = (int)std::floor(feet + PHYSICS_EPSILON);
        const int maxY = (int)std::floor(feet + PHYSICS_STEP_HEIGHT);

        float target = feet;
        for (int by = minY; by <= maxY; ++by) {
            for (int bz = minZ; bz <= maxZ; ++bz) {
                for (int bx = minX; bx <= maxX; ++bx) {
                    if (solid(bx, by, bz))
                        target = std::max(target, (float)by + 1.0f);
                }
            }
        }
        return target;
    }

    // Moves horizontally in small increments to prevent tunneling through blocks.
    void movePlayerPhysics(float dx, float dz) {
        const float distance = std::max(std::abs(dx), std::abs(dz));
        const int steps = std::max(1, (int)std::ceil(distance / 0.20f));
        const float stepX = dx / (float)steps;
        const float stepZ = dz / (float)steps;

        for (int i = 0; i < steps; ++i) {
            const float nextX = px + stepX;
            if (!physicsCollidesAt(nextX, feet, pz)) {
                px = nextX;
            } else {
                bool stepped = false;
                if (grounded && vy <= 0.0f) {
                    const float target = physicsStepTarget(nextX, pz);
                    if (target > feet + 0.001f &&
                        target <= feet + PHYSICS_STEP_HEIGHT + 0.001f &&
                        !physicsCollidesAt(nextX, target, pz)) {
                        feet = target;
                        px = nextX;
                        vy = 0.0f;
                        stepped = true;
                    }
                }
                if (!stepped)
                    vx = 0.0f;
            }

            const float nextZ = pz + stepZ;
            if (!physicsCollidesAt(px, feet, nextZ)) {
                pz = nextZ;
            } else {
                bool stepped = false;
                if (grounded && vy <= 0.0f) {
                    const float target = physicsStepTarget(px, nextZ);
                    if (target > feet + 0.001f &&
                        target <= feet + PHYSICS_STEP_HEIGHT + 0.001f &&
                        !physicsCollidesAt(px, target, nextZ)) {
                        feet = target;
                        pz = nextZ;
                        vy = 0.0f;
                        stepped = true;
                    }
                }
                if (!stepped)
                    vz = 0.0f;
            }
        }

        if (grounded && !physicsHasSupport()) {
            grounded = false;
            fallStartFeet = feet;
            fallPeakFeet = feet;
            fallTracking = true;
        }
    }

    // Applies horizontal acceleration, ground/air drag, and collision response.
    void updateHorizontalPhysics(float dt, float forward, float side, float speed) {
        const float targetX = (std::sin(yaw) * forward + std::cos(yaw) * side) * speed;
        const float targetZ = (-std::cos(yaw) * forward + std::sin(yaw) * side) * speed;
        const float acceleration = grounded ? 28.0f : 8.0f;
        const float blend = std::clamp(acceleration * dt, 0.0f, 1.0f);

        vx += (targetX - vx) * blend;
        vz += (targetZ - vz) * blend;

        if (std::abs(forward) < 0.001f && std::abs(side) < 0.001f) {
            const float drag = std::pow(grounded ? 0.60f : 0.91f, dt * 20.0f);
            vx *= drag;
            vz *= drag;
        }

        if (std::abs(vx) < 0.015f)
            vx = 0.0f;
        if (std::abs(vz) < 0.015f)
            vz = 0.0f;

        movePlayerPhysics(vx * dt, vz * dt);
    }

    // Resolves vertical movement against the player's complete body.
    bool movePlayerVertical(float displacement) {
        if (std::abs(displacement) < 0.000001f)
            return false;

        const float targetFeet = feet + displacement;
        if (!physicsCollidesAt(px, targetFeet, pz)) {
            feet = targetFeet;
            return false;
        }

        float clearFraction = 0.0f;
        float blockedFraction = 1.0f;
        for (int i = 0; i < 18; ++i) {
            const float middle = (clearFraction + blockedFraction) * 0.5f;
            const float candidate = feet + displacement * middle;
            if (physicsCollidesAt(px, candidate, pz))
                blockedFraction = middle;
            else
                clearFraction = middle;
        }

        feet += displacement * clearFraction;
        return true;
    }

    // Applies gravity, fluid movement, landing, ceiling collision, and fall damage.
    void updateVerticalPhysics(float dt, bool swimming) {
        if (spectatorMode) {
            vy = 0.0f;
            vx = 0.0f;
            vz = 0.0f;
            grounded = false;
            fallTracking = false;
            return;
        }

        if (swimming) {
            grounded = false;
            fallTracking = false;
            vy -= 2.0f * dt;
            if (feet + 1.2f < SEA_LEVEL)
                vy += 5.0f * dt;
            vy *= std::pow(0.94f, dt * 20.0f);
            vy = std::clamp(vy, -2.0f, 3.0f);
            if (movePlayerVertical(vy * dt))
                vy = 0.0f;
            return;
        }

        if (grounded && !physicsHasSupport()) {
            grounded = false;
            fallStartFeet = feet;
            fallPeakFeet = feet;
            fallTracking = true;
        }

        if (grounded && vy < 0.0f)
            vy = 0.0f;

        if (!grounded) {
            fallPeakFeet = std::max(fallPeakFeet, feet);

            // Vanilla-style gravity and per-tick air resistance, integrated by frame time.
            vy = (vy - 32.0f * dt) * std::pow(0.98f, dt * 20.0f);
            const bool collided = movePlayerVertical(vy * dt);

            if (collided) {
                if (vy < 0.0f) {
                    grounded = true;
                    if (fallTracking) {
                        const float fallDistance = std::max(0.0f, fallPeakFeet - feet);
                        if (!creativeMode && fallDistance > 6.0f) {
                            int damage = std::max(1, (int)std::floor(fallDistance - 3.0f));
                            const int absorbed = std::min(armor, damage);
                            armor -= absorbed;
                            damage -= absorbed;
                            health = std::max(0, health - damage);
                            if (health <= 0) {
                                playerDead = true;
                                swallowTimer = 0.001f;
                                deathMessage = "FELL TO DEATH";
                            } else {
                                status = "FALL DAMAGE";
                                statusFrames = 90;
                            }
                        }
                        fallTracking = false;
                        fallPeakFeet = feet;
                    }
                }
                vy = 0.0f;
            }
        }

        if (feet < -20.0f) {
            feet = 5.0f;
            vy = 0.0f;
            vx = 0.0f;
            vz = 0.0f;
            fallTracking = false;
            grounded = false;
        }
    }
