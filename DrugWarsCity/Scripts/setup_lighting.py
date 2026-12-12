"""
Add a real sun + sky to L_CityBlock_MVP so the level is lit in the editor and at Play.

The runtime world (BuildCity) fills in lighting only if the map has none, so this
script is what gives the level its permanent, saved daylight. Re-running it
replaces the previous sun/sky/fog actors (labels SUN_*, SKY_*, FOG_*).

Headless (close the editor first, or the map save fails with Error Code 32):
    UnrealEditor-Cmd.exe DrugWarsCity.uproject -ExecutePythonScript="Scripts\\setup_lighting.py" ^
        -unattended -nosplash -nullrhi
"""

import os

import unreal

MAP_PATH = "/Game/Maps/L_CityBlock_MVP"

# Exposure: "basic" = Auto Exposure Basic with a fixed EV100 (DW_EV, default 1.0),
# "none" = leave engine auto exposure alone (histogram, adapts to the scene).
EXPOSURE = os.environ.get("DW_EXPOSURE", "basic").lower()
EXPOSURE_EV = float(os.environ.get("DW_EV", "1.0"))

# Actor labels written by this script (removed on re-run).
OWN_LABELS = ("SUN_", "SKY_", "FOG_", "PP_", "EDITOR_")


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


def spawn(cls, label, location, roll=0.0, pitch=0.0, yaw=0.0):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    rotation = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
    actor = actors.spawn_actor_from_class(cls, unreal.Vector(*location), rotation)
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

    # --- sun: bright midday directional light (pitch -48 = shining DOWN) ---
    sun = spawn(unreal.DirectionalLight, "SUN_Sun", (0.0, 0.0, 3000.0), pitch=-48.0, yaw=25.0)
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
    fill = spawn(unreal.DirectionalLight, "SUN_Fill", (0.0, 0.0, 3000.0), pitch=-40.0, yaw=-135.0)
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

    # --- unbound post process: fixed exposure so nothing goes pitch black
    pp = spawn(unreal.PostProcessVolume, "SUN_PostProcess", (0.0, 0.0, 0.0))
    if pp and EXPOSURE != "none":
        try_set(pp, "unbound", True)
        settings = None
        try:
            settings = pp.get_editor_property("settings")
        except Exception as exc:
            log("post process settings read: %s" % exc)
        if settings:
            exposure = [
                ("override_auto_exposure_method", True),
                ("auto_exposure_method", unreal.AutoExposureMethod.AEM_BASIC),
                # UE5 "Min/Max Brightness" are EV100 (ExtendDefaultLuminanceRange).
                ("override_auto_exposure_min_brightness", True),
                ("auto_exposure_min_brightness", EXPOSURE_EV),
                ("override_auto_exposure_max_brightness", True),
                ("auto_exposure_max_brightness", EXPOSURE_EV),
                ("override_auto_exposure_bias", True),
                ("auto_exposure_bias", 1.0),
            ]
            for name, value in exposure:
                try_set(settings, name, value)
            try:
                pp.set_editor_property("settings", settings)
            except Exception as exc:
                log("post process settings write: %s" % exc)
            log("post process: unbound, AEM_BASIC, EV100 %.1f..%.1f" % (EXPOSURE_EV, EXPOSURE_EV))
    elif pp:
        try_set(pp, "unbound", True)
        log("post process: unbound, engine auto exposure (no overrides)")

    # --- editor-only ground: the runtime city builds its islands at Play, so
    #     without this the editor level shows landmarks floating over nothing.
    #     Hidden in game, it never affects the islands/water.
    ground = spawn(unreal.StaticMeshActor, "EDITOR_Ground", (0.0, 0.0, -2.0))
    if ground:
        try:
            comp = ground.get_editor_property("static_mesh_component")
            comp.set_mobility(unreal.ComponentMobility.STATIC)
            comp.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane.Plane"))
            landscape_mat = unreal.load_asset(
                "/Game/AdvancedVillagePack/Materials/M_Inst_Landscape.M_Inst_Landscape")
            if landscape_mat:
                comp.set_material(0, landscape_mat)
            comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            ground.set_actor_scale3d(unreal.Vector(220.0, 220.0, 1.0))
            ground.set_actor_hidden_in_game(True)
            log("editor ground plane added (hidden in game)")
        except Exception as exc:
            log("editor ground: %s" % exc)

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

    # --- verify what actually got saved -----------------------------------
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        if not label.startswith(("SUN_Sun", "SUN_Fill", "SKY_Light", "SUN_PostProcess")):
            continue
        rot = actor.get_actor_rotation()
        info = "verify %-16s loc=%s rot(roll=%.1f pitch=%.1f yaw=%.1f)" % (
            label, actor.get_actor_location(), rot.roll, rot.pitch, rot.yaw)
        for cls in (unreal.DirectionalLightComponent, unreal.SkyLightComponent):
            comp = first_component(actor, cls)
            if comp:
                for prop in ("mobility", "intensity", "atmosphere_sun_light",
                             "real_time_capture", "lower_hemisphere_is_black"):
                    try:
                        info += " %s=%s" % (prop, comp.get_editor_property(prop))
                    except Exception:
                        pass
                break
        log(info)


setup()
