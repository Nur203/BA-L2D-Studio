import { BAClickFX } from "../vendor/ba-click-fx.js";

export function useBaClickFx(deps) {
  const { baFxCanvasRef, userConfig, isEffectivelyPaused } = deps;

  let baClickFx = null;
  let targetFps = 0;
  let lastFxRenderTime = 0;
  let appliedEcoMode = null;
  let isHostIdleHidden = false;
  const baClickFxPointer = { active: new Set(), spline: new Map() };

  const setHostIdleHidden = (hidden) => {
    const next = Boolean(hidden);
    const host = baFxCanvasRef.value;
    const overlayRoot = baClickFx?.overlayRoot;
    const vis = next ? "hidden" : "";
    if (host && host.style.visibility !== vis) {
      host.style.visibility = vis;
    }
    if (overlayRoot && overlayRoot.style.visibility !== vis) {
      overlayRoot.style.visibility = vis;
    }
    isHostIdleHidden = next;
  };

  const setBaClickFxTargetFps = (fps) => {
    const next = Number(fps);
    targetFps = Number.isFinite(next) && next > 0 ? next : 0;
    lastFxRenderTime = 0;
  };

  const destroyBaClickFx = () => {
    setHostIdleHidden(false);
    baClickFx?.destroy();
    baClickFx = null;
    appliedEcoMode = null;
    lastFxRenderTime = 0;
    baClickFxPointer.active.clear();
    baClickFxPointer.spline.clear();
  };

  const clearActivePointers = () => {
    if (baClickFxPointer.active.size === 0 && baClickFxPointer.spline.size === 0) return;
    if (baClickFx) {
      for (const id of baClickFxPointer.active) {
        baClickFx.pointerUp(id);
      }
    }
    baClickFxPointer.active.clear();
    baClickFxPointer.spline.clear();
    if (!baClickFx || (baClickFx.animationFrame === null && !baClickFx._hasVisibleEffects?.())) {
      setHostIdleHidden(true);
    }
  };

  const syncBaClickFx = () => {
    if (!baClickFx) return;
    const enabled =
      userConfig.baClickFx && !userConfig.editMode && !isEffectivelyPaused();
    baClickFx.updateConfig({
      clickEnabled: Boolean(userConfig.baClickFxClick),
      trailEnabled: Boolean(userConfig.baClickFxTrail),
    });
    if (!enabled) {
      clearActivePointers();
      setHostIdleHidden(true);
    } else {
      if (!userConfig.baClickFxTrail) clearActivePointers();
      if (!baClickFx._hasVisibleEffects?.() && baClickFx.animationFrame === null) {
        setHostIdleHidden(true);
      }
    }
    baClickFx.setPaused(!enabled, { clear: !enabled });
  };

  const resizeBaClickFx = () => {
    const host = baFxCanvasRef.value;
    const rect = host?.getBoundingClientRect?.();
    const w = Math.max(1, Math.round(rect?.width || window.innerWidth));
    const h = Math.max(1, Math.round(rect?.height || window.innerHeight));
    const fxDpr = userConfig.ecoMode
      ? 0.75
      : Math.min(4, Math.max(1, window.devicePixelRatio || 1));
    baClickFx?.resize(w, h, fxDpr);
  };

  const getFxPointerCoords = (event, cachedRect = null) => {
    const host = baFxCanvasRef.value;
    if (!host) return { x: event.clientX, y: event.clientY, inside: true };
    const rect = cachedRect || host.getBoundingClientRect();
    if (!rect.width || !rect.height) {
      return { x: event.clientX, y: event.clientY, inside: true };
    }
    const inside =
      event.clientX >= rect.left &&
      event.clientX <= rect.right &&
      event.clientY >= rect.top &&
      event.clientY <= rect.bottom;
    return {
      x: event.clientX - rect.left,
      y: event.clientY - rect.top,
      inside,
    };
  };

  const createBaClickFx = () => {
    destroyBaClickFx();
    const host = baFxCanvasRef.value;
    if (!host || !userConfig.baClickFx) return;
    const eco = Boolean(userConfig.ecoMode);
    appliedEcoMode = eco;
    baClickFx = new BAClickFX({
      target: host,
      inputSource: "manual",
      themeColor: "#4ca7ff",
      themeColorMode: "relative-oklch",
      outputCompositing: "browser-overlay",
      hostCompositing: "source-over",
      hostCompositingSurface: "dom-backdrop",
      effectBackend: "webgl2",
      bloomBackend: "webgl2",
      maxDpr: eco ? 1 : 4,
      clickEnabled: Boolean(userConfig.baClickFxClick),
      trailEnabled: Boolean(userConfig.baClickFxTrail),
    });
    baClickFx.setFxParam("bloom.intensity", 1.9);
    baClickFx.setFxParam("bloom.resolutionScale", eco ? 0.25 : 0.5);
    baClickFx.setFxParam("bloom.diffusion", eco ? 5 : 7);
    baClickFx.setFxParam("trail.geometryWidth", 5.2);
    baClickFx.setFxParam("trail.width", 5.2);
    const instance = baClickFx;
    const originalOnFrame = instance._onFrame;
    if (typeof originalOnFrame === "function") {
      instance._onFrame = (timestamp) => {
        if (instance.destroyed || instance.paused) {
          lastFxRenderTime = 0;
          originalOnFrame(timestamp);
          if (!instance.destroyed) setHostIdleHidden(true);
          return;
        }
        if (targetFps > 0) {
          const minFrameMs = 1000 / targetFps;
          const now = Number.isFinite(timestamp) ? timestamp : performance.now();
          if (!lastFxRenderTime) {
            lastFxRenderTime = now;
          } else {
            const elapsedSinceRender = now - lastFxRenderTime;
            if (elapsedSinceRender < minFrameMs - 0.5) {
              instance.animationFrame = requestAnimationFrame(instance._onFrame);
              return;
            }
            lastFxRenderTime =
              elapsedSinceRender > minFrameMs * 2
                ? now
                : lastFxRenderTime + minFrameMs;
          }
        }
        originalOnFrame(timestamp);
        if (
          !instance.destroyed &&
          baClickFxPointer.active.size === 0 &&
          instance.animationFrame === null &&
          !instance._hasVisibleEffects?.()
        ) {
          setHostIdleHidden(true);
        }
      };
    }
    resizeBaClickFx();
    if (!instance._hasVisibleEffects?.()) {
      setHostIdleHidden(true);
    }
  };

  const handleBaClickResize = () => resizeBaClickFx();

  const handleBaClickPointerDown = (event) => {
    if (
      !baClickFx ||
      !userConfig.baClickFx ||
      userConfig.editMode ||
      isEffectivelyPaused()
    )
      return;
    if (!userConfig.baClickFxClick && !userConfig.baClickFxTrail) return;
    if (event.button !== undefined && event.button !== 0) return;
    if (!Number.isFinite(event.clientX) || !Number.isFinite(event.clientY)) return;
    const { x, y, inside } = getFxPointerCoords(event);
    if (!inside) return;
    if (isHostIdleHidden) setHostIdleHidden(false);
    if (!userConfig.baClickFxTrail) {
      if (userConfig.baClickFxClick) baClickFx.boom(x, y);
      return;
    }
    baClickFx.pointerDown({
      x,
      y,
      pointerId: event.pointerId,
    });
    baClickFxPointer.active.add(event.pointerId);
    baClickFxPointer.spline.set(event.pointerId, {
      prevX: x,
      prevY: y,
      midX: x,
      midY: y,
    });
  };

  const pushSmoothedTrailPoint = (pointerId, x, y) => {
    const state = baClickFxPointer.spline.get(pointerId);
    if (!state) {
      baClickFxPointer.spline.set(pointerId, {
        prevX: x,
        prevY: y,
        midX: x,
        midY: y,
      });
      baClickFx.pointerMove({ x, y, pointerId });
      return;
    }
    const dist = Math.hypot(x - state.prevX, y - state.prevY);
    if (dist < 1.5) return;
    const nextMidX = (state.prevX + x) * 0.5;
    const nextMidY = (state.prevY + y) * 0.5;
    const ax = state.midX;
    const ay = state.midY;
    const cx = state.prevX;
    const cy = state.prevY;
    const segLen =
      Math.hypot(cx - ax, cy - ay) + Math.hypot(nextMidX - cx, nextMidY - cy);
    const steps = Math.min(12, Math.max(1, Math.ceil(segLen / 8)));
    for (let s = 1; s <= steps; s++) {
      const t = s / steps;
      const mt = 1 - t;
      const qx = mt * mt * ax + 2 * mt * t * cx + t * t * nextMidX;
      const qy = mt * mt * ay + 2 * mt * t * cy + t * t * nextMidY;
      baClickFx.pointerMove({ x: qx, y: qy, pointerId });
    }
    state.prevX = x;
    state.prevY = y;
    state.midX = nextMidX;
    state.midY = nextMidY;
  };

  const handleBaClickPointerMove = (event) => {
    if (
      !baClickFx ||
      !userConfig.baClickFxTrail ||
      !baClickFxPointer.active.has(event.pointerId)
    )
      return;
    if (isHostIdleHidden) setHostIdleHidden(false);
    const coalesced =
      typeof event.getCoalescedEvents === "function"
        ? event.getCoalescedEvents()
        : null;
    const samples = coalesced && coalesced.length > 0 ? coalesced : [event];
    const cachedRect = baFxCanvasRef.value?.getBoundingClientRect?.() ?? null;
    for (let i = 0; i < samples.length; i++) {
      const sample = samples[i];
      if (!Number.isFinite(sample.clientX) || !Number.isFinite(sample.clientY))
        continue;
      const { x, y } = getFxPointerCoords(sample, cachedRect);
      pushSmoothedTrailPoint(event.pointerId, x, y);
    }
  };

  const handleBaClickPointerUp = (event) => {
    if (!baClickFxPointer.active.has(event.pointerId)) return;
    if (!baClickFx) {
      baClickFxPointer.active.delete(event.pointerId);
      baClickFxPointer.spline.delete(event.pointerId);
      return;
    }
    const state = baClickFxPointer.spline.get(event.pointerId);
    if (
      userConfig.baClickFxTrail &&
      state &&
      Math.hypot(state.prevX - state.midX, state.prevY - state.midY) >= 1.5
    ) {
      baClickFx.pointerMove({
        x: state.prevX,
        y: state.prevY,
        pointerId: event.pointerId,
      });
    }
    baClickFxPointer.spline.delete(event.pointerId);
    baClickFx.pointerUp(event.pointerId);
    baClickFxPointer.active.delete(event.pointerId);
    if (
      baClickFxPointer.active.size === 0 &&
      baClickFx.animationFrame === null &&
      !baClickFx._hasVisibleEffects?.()
    ) {
      setHostIdleHidden(true);
    }
  };

  const ensureBaClickFx = () => {
    if (userConfig.baClickFx) {
      const eco = Boolean(userConfig.ecoMode);
      if (!baClickFx) {
        createBaClickFx();
      } else if (appliedEcoMode !== eco) {
        appliedEcoMode = eco;
        baClickFx.updateConfig({ maxDpr: eco ? 1 : 4 });
        baClickFx.setFxParam("bloom.resolutionScale", eco ? 0.25 : 0.5);
        baClickFx.setFxParam("bloom.diffusion", eco ? 5 : 7);
        resizeBaClickFx();
      }
      syncBaClickFx();
    } else {
      destroyBaClickFx();
    }
  };

  const initBaClickFx = () => {
    try {
      createBaClickFx();
      syncBaClickFx();
    } catch (error) {
      console.warn("[ba-click-fx] initialization skipped", error);
      destroyBaClickFx();
    }
  };

  const attachBaClickFxListeners = () => {
    window.addEventListener("resize", handleBaClickResize);
    window.addEventListener("pointerdown", handleBaClickPointerDown);
    window.addEventListener("pointermove", handleBaClickPointerMove);
    window.addEventListener("pointerup", handleBaClickPointerUp);
    window.addEventListener("pointercancel", handleBaClickPointerUp);
    window.addEventListener("blur", clearActivePointers);
  };

  const disposeBaClickFx = () => {
    window.removeEventListener("resize", handleBaClickResize);
    window.removeEventListener("pointerdown", handleBaClickPointerDown);
    window.removeEventListener("pointermove", handleBaClickPointerMove);
    window.removeEventListener("pointerup", handleBaClickPointerUp);
    window.removeEventListener("pointercancel", handleBaClickPointerUp);
    window.removeEventListener("blur", clearActivePointers);
    destroyBaClickFx();
  };

  return {
    syncBaClickFx,
    ensureBaClickFx,
    initBaClickFx,
    attachBaClickFxListeners,
    disposeBaClickFx,
    resizeBaClickFx,
    setBaClickFxTargetFps,
  };
}
