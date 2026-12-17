// Collision bodies for viewer-side AI replicas. Included in the fingerprinted
// native bridge namespace, before heavymp_traffic_runtime.inl.
//
// The source PC's AI collides because each native AI actor owns a collision
// object (vtable 0x24190b8) beside its visual model. Replicas only had the
// model, so viewers drove through them. This creates the same engine object for
// a replica. The object is never put on the engine's own update list: the bridge
// adds its physics actor to the scene and moves it, so only two owner callbacks
// are ever used (definition lookup and contact user data). AI trailers use a
// different object with a larger owner interface and are not covered.
struct TrafficColliderOwner {
    const void* const* table;
    Ptr physics, definition;
    Placement pose;
};
static_assert(sizeof(Placement) == 32);

std::uintptr_t trafficOwnerNone(TrafficColliderOwner*) {
    return 0; // Also the contact user data: the body is anonymous world geometry.
}
std::uintptr_t trafficOwnerPose(TrafficColliderOwner* owner) {
    return reinterpret_cast<std::uintptr_t>(&owner->pose);
}
std::uintptr_t trafficOwnerMode(TrafficColliderOwner*) {
    return 1; // Ordinary (non police) AI vehicle.
}
// Mirrors the native actor: returns a referenced definition and the model offset.
bool trafficOwnerDefinition(TrafficColliderOwner* owner, Ptr* out, float* offset) {
    InterlockedIncrement(reinterpret_cast<LONG*>(owner->definition + 8));
    Ptr previous = *out;
    *out = owner->definition;
    if (previous)
        release(previous);
    for (unsigned i = 0; i < 3; ++i)
        offset[i] = -field<float>(owner->physics, 0x1a0 + i * 4);
    return true;
}
const void* const trafficOwnerTable[16] = {
    reinterpret_cast<const void*>(&trafficOwnerNone), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerPose), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerMode), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerDefinition), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerNone), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerNone), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerNone), reinterpret_cast<const void*>(&trafficOwnerNone),
    reinterpret_cast<const void*>(&trafficOwnerNone), reinterpret_cast<const void*>(&trafficOwnerNone)};

struct TrafficCollider {
    Ptr object = 0;
    TrafficColliderOwner* owner = nullptr;
    bool inScene = false, failed = false, placed = false;
};
bool trafficColliderReady = false, trafficColliderFault = false;
unsigned trafficColliderCount = 0;

bool trafficColliderSignatures() {
    const std::pair<std::size_t, std::uint64_t> entries[] = {
        {heavymp_rva(0x1304da0), 0x83485708245c8948ULL}, {heavymp_rva(0x12fae10), 0x6c894808245c8948ULL},
        {heavymp_rva(0x1689cb0), 0x83485720246c8948ULL}, {heavymp_rva(0x1689de0), 0x834840ec83485740ULL},
        {heavymp_rva(0x13d1290), 0xa1688d4855c48b48ULL}, {heavymp_rva(0x6653f0), 0x5708588948c48b48ULL},
        {heavymp_rva(0x1305040), 0x8d48564154415540ULL}, {heavymp_rva(0x1305e10), 0x83485620246c8948ULL}};
    for (const auto& entry : entries)
        if (!readable(engine + entry.first, 8) || field<std::uint64_t>(engine, entry.first) != entry.second)
            return false;
    return field<Ptr>(engine, heavymp_rva(0x241b628)) == engine + heavymp_rva(0x1304e50) &&
           field<Ptr>(engine, heavymp_rva(0x241b628) + 0x48) == engine + heavymp_rva(0x1305040) &&
           field<Ptr>(engine, heavymp_rva(0x241b628) + 0x50) == engine + heavymp_rva(0x1305e10);
}
// Engine placement pipeline of the native actor, starting from the rendered
// root model: undo the model offset, add the shape offset, then the definition's.
bool trafficColliderPose(const TrafficCollider& c, Ptr physics, Ptr definition, Placement* pose) {
    const Ptr models = field<Ptr>(physics, 0x30);
    if (!field<std::size_t>(physics, 0x38) || !readable(models, 8))
        return false;
    const Ptr root = field<Ptr>(models, 0);
    if (!readable(root, 0x50))
        return false;
    *pose = field<Placement>(root, 0x30);
    call<void>(heavymp_rva(0x13d1290), pose, reinterpret_cast<float*>(physics + 0x1a0));
    call<void>(heavymp_rva(0x13d1290), pose, reinterpret_cast<float*>(c.object + 0x64));
    call<void>(heavymp_rva(0x6653f0), definition, pose);
    return true;
}
bool trafficColliderNearLocal(const Placement& pose, Ptr world) {
    const Ptr actor = field<Ptr>(world, 0x31b0);
    if (!readable(actor, 0x20))
        return true;
    const Ptr local = field<Ptr>(actor, 0x18);
    if (!readable(local, 0x2a4) || field<Ptr>(local, 0) != engine + heavymp_rva(0x2334908))
        return true;
    const auto touches = [&](Ptr physics) {
        Placement own{};
        method<void>(physics, 0xf8, &own);
        const double dx = (pose.x + pose.sx * 512.0) - (own.x + own.sx * 512.0),
                     dz = (pose.z + pose.sz * 512.0) - (own.z + own.sz * 512.0);
        return std::abs(pose.y - own.y) < 6 && dx * dx + dz * dz < 100;
    };
    if (touches(local))
        return true;
    for (unsigned i = 0; i < 10; ++i) {
        const Ptr trailer = localTrailerPhysics(i);
        if (!trailer)
            break;
        if (touches(trailer))
            return true;
    }
    return false;
}
void trafficColliderSceneRemove(TrafficCollider& c) {
    if (!c.inScene)
        return;
    c.inScene = false;
    if (trafficColliderCount)
        --trafficColliderCount;
    call<void>(heavymp_rva(0x1689de0), field<Ptr>(c.object, 0x20));
}
void trafficColliderDestroy(TrafficCollider& c) {
    __try {
        if (c.object) {
            trafficColliderSceneRemove(c);
            method<void>(c.object, 0, static_cast<unsigned>(1));
        }
        delete c.owner;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        trafficColliderFault = true;
        log("[HeavyMP traffic] Collision release fault; AI collisions disabled.");
    }
    c.object = 0;
    c.owner = nullptr;
    c.inScene = c.placed = false;
}
bool trafficColliderCreate(TrafficCollider& c, Ptr physics, Ptr definition) {
    c.owner = new (std::nothrow) TrafficColliderOwner{trafficOwnerTable, physics, definition, {}};
    if (!c.owner)
        return false;
    const Ptr allocation = call<Ptr>(heavymp_rva(0x1d55408), size_t{0x1a0});
    if (!allocation)
        return false;
    c.object = call<Ptr>(heavymp_rva(0x1304da0), allocation, c.owner);
    if (!readable(c.object, 0x1a0) || field<Ptr>(c.object, 0) != engine + heavymp_rva(0x241b628)) {
        c.object = 0;
        return false;
    }
    if (!method<unsigned char>(c.object, 0x48, static_cast<unsigned char>(1)) ||
        !readable(field<Ptr>(c.object, 0x20), 0x100))
        return false;
    method<void>(c.object, 0x50, static_cast<unsigned>(1));
    return true;
}
void trafficColliderStep(TrafficCollider& c, Ptr physics, Ptr definition, Ptr world) {
    if (!c.object) {
        if (!loadBudget.take(HeavyMpLoadKind::Attach, workClock()))
            return;
        if (!trafficColliderCreate(c, physics, definition)) {
            trafficColliderDestroy(c);
            c.failed = true;
            log("[HeavyMP traffic] AI collision body could not be created; replica stays ghost.");
            return;
        }
    }
    const Ptr body = field<Ptr>(c.object, 0x20), scene = field<Ptr>(world, 0x2da0);
    Placement pose{};
    if (!scene || !trafficColliderPose(c, physics, definition, &pose))
        return;
    // A relocation must never drag a solid body through the player.
    if (c.placed) {
        const Placement& old = c.owner->pose;
        const double dx = (pose.x + pose.sx * 512.0) - (old.x + old.sx * 512.0),
                     dz = (pose.z + pose.sz * 512.0) - (old.z + old.sz * 512.0);
        if (dx * dx + dz * dz > 100)
            trafficColliderSceneRemove(c);
    }
    c.owner->pose = pose;
    c.placed = true;
    if (!c.inScene && trafficColliderNearLocal(pose, world))
        return;
    method<void>(body, 0x110, &pose);
    if (!c.inScene) {
        call<void>(heavymp_rva(0x1689cb0), body, scene);
        c.inScene = true;
        if (++trafficColliderCount == 1)
            log("[HeavyMP traffic] First AI collision body added; in-game confirmation required.");
    }
}
void trafficColliderUpdate(TrafficCollider& c, Ptr physics, Ptr definition, Ptr world) {
    if (!trafficColliderReady || trafficColliderFault || c.failed)
        return;
    __try {
        trafficColliderStep(c, physics, definition, world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        trafficColliderFault = true;
        log("[HeavyMP traffic] AI collision fault; AI collisions disabled, replicas preserved.");
        trafficColliderDestroy(c);
    }
}
