"""
Add a real sun + sky to L_CityBlock_MVP so the level is lit in the editor and at Play.

The runtime world (BuildCity) fills in lighting only if the map has none, so this
script is what gives the level its permanent, saved daylight. Re-running it
replaces the previous sun/sky/fog actors (labels SUN_*, SKY_*, FOG_*).

Headless (close the editor first, or the map save fails with Error Code 32):
    UnrealEditor-Cmd.exe DrugWarsCity.uproject -ExecutePythonScript="Scripts\\setup_lighting.py" ^
        -unattended -nosplash -nullrhi
"""

import unreal

MAP_PATH = "/Game/Maps/L_CityBlock_MVP"

# Actor labels written by this script (removed on re-run).
OWN_LABELS = ("SUN_", "SKY_", "FOG_")


def log(msg):
    unreal.log("[DW lights] " + msg)


def components_of(actor):
    """Every component on the actor (works on UE 5.8 Python)."""
    try:
        return list(actor.get_components_by_class(unreal.ActorComponent))
    except Exception:
        pass
    out = []
    try:
        for prop in ("light_component", "directional_light_component",
                     "sky_light_component", "sky_atmosphere_component",
                     "exponential_height_fog_component"):
            try:
                comp = actor.get_editor_property(prop)
            except Exception:
                comp = None
            if comp:
                out.append(comp)
    except Exception:
        pass
    return out


def first_component(actor, cls):
    for comp in components_of(actor):
        if isinstance(comp, cls):
            return comp
    return None


def try_set(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        log("  could not set %s: %s" % (name, exc))
        return False


def spawn(cls, label, location, rotation=(0.0, 0.0, 0.0)):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = actors.spawn_actor_from_class(
        cls, unreal.Vector(*location), unreal.Rotator(*rotation))
    if actor:
        actor.set_actor_label(label)
    return actor


def make_light_movable(comp):
    try_set(comp, "mobility", unreal.ComponentMobility.MOVABLE)


def setup():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level.load_level(MAP_PATH):
        log("ERROR could not load " + MAP_PATH)
        return

    removed = 0
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label().startswith(OWN_LABELS):
            actors.destroy_actor(actor)
            removed += 1
    log("removed %d previous light actors" % removed)

    # --- sun: bright midday directional light -----------------------------
    sun = spawn(unreal.DirectionalLight, "SUN_Sun", (0.0, 0.0, 3000.0), (-48.0, 25.0, 0.0))
    sun_ok = False
    if sun:
        comp = first_component(sun, unreal.DirectionalLightComponent)
        if comp:
            make_light_movable(comp)
            try_set(comp, "intensity", 10.0)            # lux-ish UE sunlight
            try_set(comp, "light_color", unreal.Color(r=255, g=246, b=232, a=255))
            try_set(comp, "cast_shadows", True)
            try_set(comp, "atmosphere_sun_light", True)
            try_set(comp, "light_source_angle", 0.6)
            sun_ok = True
    log("sun: %s" % ("ok" if sun_ok else "FAILED"))

    # --- soft fill from the opposite side (no shadows) ---------------------
    fill = spawn(unreal.DirectionalLight, "SUN_Fill", (0.0, 0.0, 3000.0), (-55.0, -135.0, 0.0))
    if fill:
        comp = first_component(fill, unreal.DirectionalLightComponent)
        if comp:
            make_light_movable(comp)
            try_set(comp, "intensity", 1.5)
            try_set(comp, "light_color", unreal.Color(r=205, g=218, b=255, a=255))
            try_set(comp, "cast_shadows", False)
            try_set(comp, "atmosphere_sun_light", False)

    # --- sky light (ambient bounce from the sky) --------------------------
    sky = spawn(unreal.SkyLight, "SKY_Light", (0.0, 0.0, 1000.0))
    if sky:
        comp = first_component(sky, unreal.SkyLightComponent)
        if comp:
            make_light_movable(comp)
            try_set(comp, "real_time_capture", True)
            try_set(comp, "intensity", 1.0)
            try_set(comp, "lower_hemisphere_is_black", False)

    # --- sky atmosphere (gives the blue sky + aerial perspective) ---------
    spawn(unreal.SkyAtmosphere, "SKY_Atmosphere", (0.0, 0.0, 0.0))

    # --- light haze so distance reads well --------------------------------
    fog = spawn(unreal.ExponentialHeightFog, "FOG_Haze", (0.0, 0.0, 0.0))
    if fog:
        comp = first_component(fog, unreal.ExponentialHeightFogComponent)
        if comp:
            try_set(comp, "fog_density", 0.008)
            try_set(comp, "fog_height_falloff", 0.2)

    # --- make sure the level is not relying on a stale light build --------
    world = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    try:
        settings = None
        for actor in world.get_all_level_actors():
            if isinstance(actor, unreal.WorldSettings):
                settings = actor
                break
        if settings:
            try_set(settings, "force_no_precomputed_lighting", True)
    except Exception as exc:
        log("world settings: %s" % exc)

    level.save_current_level()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)

    labels = [a.get_actor_label() for a in actors.get_all_level_actors()
              if a.get_actor_label().startswith(OWN_LABELS)]
    log("saved %s with lights: %s" % (MAP_PATH, ", ".join(sorted(labels))))


setup()
