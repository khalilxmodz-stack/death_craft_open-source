    // Minecraft-style player movement. World coordinates are blocks; velocity is blocks/second.
    static constexpr float PHYSICS_HALF_WIDTH = 0.30f;
    static constexpr float PHYSICS_PLAYER_HEIGHT = 1.80f;
    static constexpr float PHYSICS_EPSILON = 0.0001f;
    static constexpr float PHYSICS_STEP_HEIGHT = 0.60f;
    static constexpr float PHYSICS_TICK = 0.05f;

    // Tests the complete player AABB against solid voxel blocks.
    bool physicsCollidesAt(float x, float feetY, float z) {
        const int minX = (int)std::floor(x - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxX = (int)std::floor(x + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        const int minY = (int)std::floor(feetY + PHYSICS_EPSILON);
        const int maxY = (int)std::floor(feetY + PHYSICS_PLAYER_HEIGHT - PHYSICS_EPSILON);
        const int minZ = (int)std::floor(z - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxZ = (int)std::floor(z + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        for (int by = minY; by <= maxY; ++by)
            for (int bz = minZ; bz <= maxZ; ++bz)
                for (int bx = minX; bx <= maxX; ++bx)
                    if (solid(bx, by, bz))
                        return true;
        return false;
    }

    // Checks ground support at an arbitrary horizontal position.
    bool physicsHasSupportAt(float x, float z) {
        return physicsCollidesAt(x, feet - 0.055f, z);
    }

    bool physicsHasSupport() {
        return physicsHasSupportAt(px, pz);
    }

    // Ground slipperiness is multiplied by vanilla's 0.91 movement drag.
    float physicsGroundFriction() const {
        const int x = (int)std::floor(px);
        const int y = (int)std::floor(feet - 0.01f);
        const int z = (int)std::floor(pz);
        const uint8_t block = blockAt(x, y, z);
        float slipperiness = 0.60f;
        switch (block) {
            case 29:
                slipperiness = 0.98f;
                break;  // Ice.
            case 30:
                slipperiness = 0.98f;
                break;  // Packed ice.
            case 31:
                slipperiness = 0.989f;
                break;  // Blue ice.
            case 32:
                slipperiness = 0.80f;
                break;  // Slime.
            case 33:
                slipperiness = 0.40f;
                break;  // Honey.
            case 34:
                slipperiness = 0.40f;
                break;  // Soul sand.
            default:
                break;
        }
        return slipperiness * 0.91f;
    }

    // Finds a block top within the vanilla 0.6-block step height.
    float physicsStepTarget(float x, float z) {
        const int minX = (int)std::floor(x - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxX = (int)std::floor(x + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        const int minZ = (int)std::floor(z - PHYSICS_HALF_WIDTH + PHYSICS_EPSILON);
        const int maxZ = (int)std::floor(z + PHYSICS_HALF_WIDTH - PHYSICS_EPSILON);
        const int minY = (int)std::floor(feet + PHYSICS_EPSILON);
        const int maxY = (int)std::floor(feet + PHYSICS_STEP_HEIGHT);
        float target = feet;
        for (int by = minY; by <= maxY; ++by)
            for (int bz = minZ; bz <= maxZ; ++bz)
                for (int bx = minX; bx <= maxX; ++bx)
                    if (solid(bx, by, bz))
                        target = std::max(target, (float)by + 1.0f);
        return target;
    }

    // Sneaking clamps movement in 0.05-block increments before the player loses support.
    void physicsClampSneakEdge(float& dx, float& dz) {
        if (!sneakHeld || !grounded)
            return;
        const float increment = 0.05f;
        while (std::abs(dx) > 0.0001f && !physicsHasSupportAt(px + dx, pz))
            dx -= std::copysign(std::min(increment, std::abs(dx)), dx);
        while (std::abs(dz) > 0.0001f && !physicsHasSupportAt(px, pz + dz))
            dz -= std::copysign(std::min(increment, std::abs(dz)), dz);
        while (std::abs(dx) > 0.0001f && std::abs(dz) > 0.0001f &&
               !physicsHasSupportAt(px + dx, pz + dz)) {
            dx -= std::copysign(std::min(increment, std::abs(dx)), dx);
            dz -= std::copysign(std::min(increment, std::abs(dz)), dz);
        }
    }

    // Resolves horizontal movement per axis, allowing wall sliding without tunnelling.
    void movePlayerPhysics(float dx, float dz) {
        physicsClampSneakEdge(dx, dz);
        const float distance = std::max(std::abs(dx), std::abs(dz));
        const int steps = std::max(1, (int)std::ceil(distance / 0.08f));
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
                    if (target > feet + 0.001f && target <= feet + PHYSICS_STEP_HEIGHT + 0.001f &&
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
                    if (target > feet + 0.001f && target <= feet + PHYSICS_STEP_HEIGHT + 0.001f &&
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

    // Applies vanilla-like per-tick acceleration, block friction, air drag and fluid drag.
    void updateHorizontalPhysics(float dt, float forward, float side, bool swimming) {
        float remaining = std::min(dt, 0.10f);
        while (remaining > 0.00001f) {
            const float step = std::min(PHYSICS_TICK, remaining);
            const float tickScale = step / PHYSICS_TICK;
            float inputLength = std::sqrt(forward * forward + side * side);
            if (inputLength > 1.0f) {
                forward /= inputLength;
                side /= inputLength;
                inputLength = 1.0f;
            }
            const float inputX = std::sin(yaw) * forward + std::cos(yaw) * side;
            const float inputZ = -std::cos(yaw) * forward + std::sin(yaw) * side;
            const bool sprinting = sprintHeld && !sneakHeld && forward > 0.05f;
            const float modeScale = sneakHeld ? 0.30f : (sprinting ? 1.30f : 1.0f);
            const float acceleration = swimming ? 2.10f : (grounded ? 1.96f : 0.40f);
            vx += inputX * acceleration * modeScale * tickScale;
            vz += inputZ * acceleration * modeScale * tickScale;
            const float maxSpeed =
                swimming ? 2.35f : (sneakHeld ? 1.45f : (sprinting ? 5.90f : 4.70f));
            const float horizontalSpeed = std::sqrt(vx * vx + vz * vz);
            if (horizontalSpeed > maxSpeed) {
                const float scale = maxSpeed / horizontalSpeed;
                vx *= scale;
                vz *= scale;
            }

            float drag = swimming ? 0.84f : (grounded ? physicsGroundFriction() : 0.91f);
            if (inputLength < 0.001f && !swimming && !grounded)
                drag = 0.91f;
            movePlayerPhysics(vx * step, vz * step);
            const float friction = std::pow(drag, tickScale);
            vx *= friction;
            vz *= friction;
            if (std::abs(vx) < 0.002f)
                vx = 0.0f;
            if (std::abs(vz) < 0.002f)
                vz = 0.0f;
            remaining -= step;
        }
    }

    // Resolves vertical displacement against the full player AABB.
    bool movePlayerVertical(float displacement) {
        if (std::abs(displacement) < 0.000001f)
            return false;
        if (!physicsCollidesAt(px, feet + displacement, pz)) {
            feet += displacement;
            return false;
        }
        float clearFraction = 0.0f, blockedFraction = 1.0f;
        for (int i = 0; i < 20; ++i) {
            const float middle = (clearFraction + blockedFraction) * 0.5f;
            if (physicsCollidesAt(px, feet + displacement * middle, pz))
                blockedFraction = middle;
            else
                clearFraction = middle;
        }
        feet += displacement * clearFraction;
        return true;
    }

    // Gravity, jumping, water resistance, landing and vanilla fall-damage threshold.
    void updateVerticalPhysics(float dt, bool swimming) {
        if (spectatorMode) {
            vy = vx = vz = 0.0f;
            grounded = false;
            fallTracking = false;
            return;
        }
        float remaining = std::min(dt, 0.10f);
        while (remaining > 0.00001f) {
            const float step = std::min(PHYSICS_TICK, remaining);
            const float tickScale = step / PHYSICS_TICK;
            const float immersion = waterImmersion();
            if (immersion > 0.08f) {
                grounded = false;
                fallTracking = false;
                // Water adds buoyancy and strong drag; deeper immersion slows falling.
                vy = (vy - 9.8f * step + 5.2f * immersion * step) * std::pow(0.82f, tickScale);
                vy = std::clamp(vy, -3.2f, 3.4f);
                if (movePlayerVertical(vy * step))
                    vy = 0.0f;
            } else {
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
                    vy = (vy - 32.0f * step) * std::pow(0.98f, tickScale);
                    const bool collided = movePlayerVertical(vy * step);
                    if (collided) {
                        if (vy < 0.0f) {
                            grounded = true;
                            if (fallTracking) {
                                const float fallDistance = std::max(0.0f, fallPeakFeet - feet);
                                if (!creativeMode && fallDistance > 3.0f) {
                                    int damage =
                                        fallDistance >= 10.0f
                                            ? health + armor
                                            : std::max(1, (int)std::floor(fallDistance - 3.0f));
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
            }
            remaining -= step;
        }
        if (feet < -20.0f) {
            feet = 5.0f;
            vy = vx = vz = 0.0f;
            fallTracking = false;
            grounded = false;
        }
    }
