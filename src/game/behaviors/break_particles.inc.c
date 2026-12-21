// break_particles.inc.c

void spawn_triangle_break_particles_with_priority(s16 numTris, s16 triModel, f32 scale,
                                                  s16 triAnimState, enum ParticlePriority priority) {
    struct Object *triangle;
    s32 i;

    s16 burstCount = particle_budget_burst_count(priority, numTris);
    for (i = 0; i < burstCount; i++) {
        triangle = try_spawn_particle(o, triModel, bhvBreakBoxTriangle, priority);
        if (triangle == NULL) {
            break;
        }
        triangle->oAnimState = triAnimState;
        triangle->oPosY += 100.0f;
        triangle->oMoveAngleYaw = random_u16();
        triangle->oFaceAngleYaw = triangle->oMoveAngleYaw;
        triangle->oFaceAnglePitch = random_u16();
        triangle->oVelY = random_f32_around_zero(50.0f);

        if (triModel == MODEL_DIRT_ANIMATION || triModel == MODEL_SL_CRACKED_ICE_CHUNK) {
            triangle->oAngleVelPitch = 0xF00;
            triangle->oAngleVelYaw = 0x500;
        } else {
            triangle->oAngleVelPitch = 0x80 * (s32) (random_float() + 50.0f);
        }
        triangle->oForwardVel = 30.0f;
        obj_scale(triangle, scale);
    }
}

void spawn_triangle_break_particles(s16 numTris, s16 triModel, f32 scale, s16 triAnimState) {
    spawn_triangle_break_particles_with_priority(numTris, triModel, scale, triAnimState,
                                                 PARTICLE_PRIORITY_DEBRIS);
}

// Scatter yellow fragments over the face and both angled panes.
void spawn_clock_glass_shards(void) {
    s32 count = particle_budget_burst_count(PARTICLE_PRIORITY_DEBRIS, 36);
    for (s32 i = 0; i < count; i++) {
        struct Object *shard =
            try_spawn_particle(o, MODEL_DIRT_ANIMATION, bhvBreakBoxTriangle, PARTICLE_PRIORITY_DEBRIS);
        if (shard == NULL) {
            break;
        }
        f32 x = random_f32_around_zero(400.0f);
        shard->oPosX = -204.0f + x;
        shard->oPosY = 2432.0f + random_f32_around_zero(344.0f);
        shard->oPosZ = 7027.0f + MAX(0.0f, ABS(x) - 153.0f) * 2.0f;
        shard->oAnimState = 4;
        shard->oMoveAngleYaw = 0x6000 + (random_u16() >> 2);
        shard->oFaceAngleYaw = random_u16();
        shard->oFaceAnglePitch = random_u16();
        shard->oAngleVelPitch = 0xF00;
        shard->oAngleVelYaw = 0x500;
        shard->oForwardVel = 8.0f + random_float() * 18.0f;
        shard->oVelY = 6.0f + random_f32_around_zero(32.0f);
        obj_scale(shard, 0.5f + random_float());
    }
}

// Spawn first, so even a reserve-limited burst can be centered using the actual count.
static void spawn_box_star_burst(s32 requested, s16 anim) {
    struct Object *stars[20];
    s32 budget = particle_budget_burst_count(PARTICLE_PRIORITY_DEBRIS, requested);
    s32 count = 0;
    u16 phase = 0;
    for (; count < budget && count < (s32) ARRAY_COUNT(stars); count++) {
        struct Object *star =
            try_spawn_particle(o, MODEL_CARTOON_STAR, bhvBreakBoxTriangle, PARTICLE_PRIORITY_DEBRIS);
        if (star == NULL) {
            break;
        }
        stars[count] = star;
        star->oAnimState = anim;
        star->oPosY += 100.0f;
        // Preserve the old RNG stream, including the random visual spin.
        u16 yaw = random_u16();
        if (count == 0) {
            phase = yaw;
        }
        star->oFaceAnglePitch = random_u16();
        (void) random_f32_around_zero(50.0f);
        star->oAngleVelPitch = 0x80 * (s32) (random_float() + 50.0f);
        star->oDebrisFixedVelocity = TRUE;
        obj_scale(star, 0.3f);
    }

    // A lone particle stays at the center. An odd burst uses three equatorial
    // directions; the remaining particles are exact antipodal pairs.
    if (count == 1) {
        stars[0]->oMoveAngleYaw = stars[0]->oFaceAngleYaw = phase;
        stars[0]->oVelX = stars[0]->oVelY = stars[0]->oVelZ = 0.0f;
        stars[0]->oForwardVel = 0.0f;
        return;
    }
    s32 equator = count & 1 ? 3 : 0;
    s32 pairs = (count - equator) / 2;
    const f32 radius = 34.641016f;
    for (s32 i = 0; i < equator; i++) {
        struct Object *star = stars[i];
        u16 yaw = phase + i * 0x10000 / 3;
        star->oMoveAngleYaw = star->oFaceAngleYaw = yaw;
        star->oForwardVel = radius;
        // Close the equatorial triangle exactly despite sine-table quantization.
        star->oVelX = i == 2 ? -(stars[0]->oVelX + stars[1]->oVelX) : radius * sins(yaw);
        star->oVelY = 0.0f;
        star->oVelZ = i == 2 ? -(stars[0]->oVelZ + stars[1]->oVelZ) : radius * coss(yaw);
    }
    for (s32 i = 0; i < pairs; i++) {
        struct Object *upper = stars[equator + 2 * i];
        struct Object *lower = stars[equator + 2 * i + 1];
        u16 yaw = phase + i * 0x10000 / pairs;
        // Larger bursts cover two latitudes per hemisphere.
        f32 horizontal = pairs > 4 && (i & 1) ? 17.320508f : 30.0f;
        f32 vertical = pairs > 4 && (i & 1) ? 30.0f : 17.320508f;
        upper->oMoveAngleYaw = upper->oFaceAngleYaw = yaw;
        lower->oMoveAngleYaw = lower->oFaceAngleYaw = yaw + 0x8000;
        upper->oForwardVel = lower->oForwardVel = horizontal;
        upper->oVelX = horizontal * sins(yaw);
        upper->oVelY = vertical;
        upper->oVelZ = horizontal * coss(yaw);
        lower->oVelX = -upper->oVelX;
        lower->oVelY = -upper->oVelY;
        lower->oVelZ = -upper->oVelZ;
    }
}
