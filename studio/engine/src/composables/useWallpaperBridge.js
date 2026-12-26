import { clamp } from "../js/effectUtils.js";

const parseWeColor = (weColorStr, defaultColor) => {
  if (!weColorStr || typeof weColorStr !== "string") return defaultColor;
  const parts = weColorStr.trim().split(/\s+/).map(Number);
  if (parts.length >= 3 && parts.every((n) => !Number.isNaN(n))) {
    const [r, g, b] = parts.map((v) => Math.round(clamp(v, 0, 1) * 255));
    return `rgb(${r}, ${g}, ${b})`;
  }
  return weColorStr;
};

const earlyQueue = [];
const earlyListener = {
  applyUserProperties: (properties) => earlyQueue.push(["applyUserProperties", properties]),
  applyGeneralProperties: (properties) => earlyQueue.push(["applyGeneralProperties", properties]),
  setPaused: (isPaused) => earlyQueue.push(["setPaused", isPaused]),
};
if (typeof window !== "undefined" && !window.wallpaperPropertyListener) {
  window.wallpaperPropertyListener = earlyListener;
}

export function useWallpaperBridge(deps) {
  const {
    userConfig,
    DEFAULT_USER_CONFIG,
    defaultSubtitlePos,
    getActiveCharacter,
    ensureBaClickFx,
    syncPostProcessToggles,
    applyEditModeState,
    setWpPaused,
    syncPauseState,
    setTargetFps,
    triggerBubblePreview,
    clearBubblePreview,
    onTransformChanged,
  } = deps;

  let hasAppliedPropsOnce = false;

  const wpListener = {
    applyUserProperties: function (properties) {
      let baFxChanged = false;
      let ppChanged = false;
      let transformChanged = false;
      let audioChanged = false;
      let bubbleCfgChanged = false;
      if (properties.ba_click_fx?.value !== undefined) {
        userConfig.baClickFx = Boolean(properties.ba_click_fx.value);
        baFxChanged = true;
      }
      if (properties.ba_click_fx_click?.value !== undefined) {
        userConfig.baClickFxClick = Boolean(properties.ba_click_fx_click.value);
        baFxChanged = true;
      }
      if (properties.ba_click_fx_trail?.value !== undefined) {
        userConfig.baClickFxTrail = Boolean(properties.ba_click_fx_trail.value);
        baFxChanged = true;
      }
      if (properties.eco_mode?.value !== undefined) {
        const nextEco = Boolean(properties.eco_mode.value);
        if (userConfig.ecoMode !== nextEco) {
          userConfig.ecoMode = nextEco;
          ppChanged = true;
          baFxChanged = true;
          getActiveCharacter()?.setBgmStreamingMode?.(nextEco);
        }
      }
      if (properties.edit_mode?.value !== undefined) {
        applyEditModeState(properties.edit_mode.value);
        transformChanged = true;
      }
      if (properties.debug_mode?.value !== undefined) {
        userConfig.debugShowDragArea = properties.debug_mode.value;
        transformChanged = true;
      }
      if (properties.show_fps?.value !== undefined) {
        userConfig.showFps = Boolean(properties.show_fps.value);
      }
      if (properties.skip_intro?.value !== undefined) {
        userConfig.skipIntro = Boolean(properties.skip_intro.value);
        if (userConfig.skipIntro) {
          const ch = getActiveCharacter();
          if (ch?.isStartAnimPlaying) ch.skipActiveIntro?.();
        }
      }
      if (properties.bgm_volume?.value !== undefined) {
        userConfig.bgmVolume = properties.bgm_volume.value / 100;
        audioChanged = true;
      }
      if (properties.voice_volume?.value !== undefined) {
        userConfig.voiceVolume = properties.voice_volume.value / 100;
        audioChanged = true;
      }
      if (properties.l2d_scale?.value !== undefined) {
        userConfig.l2dScale = properties.l2d_scale.value;
        transformChanged = true;
      }
      if (properties.l2d_offset_x?.value !== undefined) {
        userConfig.l2dOffsetX = properties.l2d_offset_x.value;
        transformChanged = true;
      }
      if (properties.l2d_offset_y?.value !== undefined) {
        userConfig.l2dOffsetY = properties.l2d_offset_y.value;
        transformChanged = true;
      }
      if (properties.subtitle_show?.value !== undefined) {
        userConfig.subtitleShow = properties.subtitle_show.value;
      }
      if (properties.subtitle_display_mode?.value !== undefined) {
        const nextMode =
          properties.subtitle_display_mode.value === "memorial" ? "memorial" : "bubble";
        userConfig.subtitleDisplayMode = nextMode;
        if (nextMode !== "bubble") clearBubblePreview?.();
      }
      if (properties.bubble_tail?.value !== undefined) {
        const rawTail = String(properties.bubble_tail.value);
        const nextTail =
          rawTail === "left" || rawTail === "right" || rawTail === "none" ? rawTail : "auto";
        if (userConfig.bubbleTail !== nextTail) {
          userConfig.bubbleTail = nextTail;
          bubbleCfgChanged = true;
        }
      }
      if (properties.bubble_offset_x?.value !== undefined) {
        const val = Number(properties.bubble_offset_x.value);
        if (Number.isFinite(val)) {
          const nx = clamp(Math.round(val), -600, 600);
          if (userConfig.bubbleOffsetX !== nx) {
            userConfig.bubbleOffsetX = nx;
            bubbleCfgChanged = true;
          }
        }
      }
      if (properties.bubble_offset_y?.value !== undefined) {
        const val = Number(properties.bubble_offset_y.value);
        if (Number.isFinite(val)) {
          const ny = clamp(Math.round(val), -400, 400);
          if (userConfig.bubbleOffsetY !== ny) {
            userConfig.bubbleOffsetY = ny;
            bubbleCfgChanged = true;
          }
        }
      }
      if (properties.subtitle_size?.value !== undefined) {
        userConfig.subtitleSize = properties.subtitle_size.value;
      }
      if (properties.subtitle_pos_x?.value !== undefined) {
        const posX = properties.subtitle_pos_x.value;
        defaultSubtitlePos.posX = posX;
        userConfig.subtitlePosX = posX;
      }
      if (properties.subtitle_pos_y?.value !== undefined) {
        const posY = properties.subtitle_pos_y.value;
        defaultSubtitlePos.posY = posY;
        userConfig.subtitlePosY = posY;
      }
      if (properties.subtitle_color?.value !== undefined) {
        userConfig.subtitleColor = parseWeColor(
          properties.subtitle_color.value,
          DEFAULT_USER_CONFIG.subtitleColor,
        );
      }
      if (properties.bokeh_show?.value !== undefined) {
        userConfig.bokehShow = properties.bokeh_show.value;
      }
      if (properties.bokeh_opacity?.value !== undefined) {
        const val = Number(properties.bokeh_opacity.value);
        if (Number.isFinite(val)) {
          userConfig.bokehOpacity = val;
        }
      }
      if (properties.glitter_show?.value !== undefined) {
        userConfig.glitterShow = properties.glitter_show.value;
      }
      if (properties.glitter_opacity?.value !== undefined) {
        const val = Number(properties.glitter_opacity.value);
        if (Number.isFinite(val)) {
          userConfig.glitterOpacity = val;
        }
      }
      const ppPropMap = {
        pp_chromatic_aberration: "ppChromaticAberration",
        pp_color_adjustments: "ppColorAdjustments",
        pp_depth_of_field: "ppDepthOfField",
        pp_lift_gamma_gain: "ppLiftGammaGain",
        pp_panini_projection: "ppPaniniProjection",
      };
      for (const [propKey, cfgKey] of Object.entries(ppPropMap)) {
        if (properties[propKey]?.value !== undefined) {
          userConfig[cfgKey] = Boolean(properties[propKey].value);
          ppChanged = true;
        }
      }
      if (ppChanged) syncPostProcessToggles();
      if (baFxChanged) ensureBaClickFx();
      const activeCharacter = getActiveCharacter();
      if (activeCharacter) {
        if (transformChanged) {
          activeCharacter.updateTransformAndBounds({ preserveSubtitle: true });
          onTransformChanged?.();
        }
        if (audioChanged) {
          activeCharacter.updateAudioVolumes();
        }
        if (
          hasAppliedPropsOnce &&
          bubbleCfgChanged &&
          userConfig.subtitleDisplayMode === "bubble"
        ) {
          triggerBubblePreview?.();
        }
      }
      hasAppliedPropsOnce = true;
    },
    applyGeneralProperties: function (properties) {
      if (!properties || !("fps" in properties)) return;
      const rawVal =
        properties.fps && typeof properties.fps === "object"
          ? properties.fps.value
          : properties.fps;
      const rawFps = Number(rawVal);
      setTargetFps?.(
        Number.isFinite(rawFps) && rawFps > 0 ? clamp(Math.round(rawFps), 1, 240) : 0,
      );
    },
    setPaused: function (isPaused) {
      setWpPaused(Boolean(isPaused));
      syncPauseState();
    },
  };

  const attachWallpaperBridge = () => {
    window.wallpaperPropertyListener = wpListener;
    if (earlyQueue.length > 0) {
      for (const [method, arg] of earlyQueue.splice(0, earlyQueue.length)) {
        wpListener[method]?.(arg);
      }
    }
  };

  const detachWallpaperBridge = () => {
    if (window.wallpaperPropertyListener === wpListener) {
      delete window.wallpaperPropertyListener;
    }
  };

  return {
    attachWallpaperBridge,
    detachWallpaperBridge,
  };
}
