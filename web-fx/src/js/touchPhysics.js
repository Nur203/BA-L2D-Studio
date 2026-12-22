import { clamp } from "./effectUtils.js";

const checkInBounds = (
  x,
  y,
  px,
  py,
  halfWidth,
  halfHeight,
  offsetX,
  offsetY,
  angle = 0,
) => {
  const translatedX = x - px - offsetX;
  const translatedY = y - py - offsetY;
  if (angle !== 0) {
    const cos = Math.cos(-angle);
    const sin = Math.sin(-angle);
    const rotatedX = translatedX * cos - translatedY * sin;
    const rotatedY = translatedX * sin + translatedY * cos;
    return Math.abs(rotatedX) < halfWidth && Math.abs(rotatedY) < halfHeight;
  }
  return (
    Math.abs(translatedX) < halfWidth && Math.abs(translatedY) < halfHeight
  );
};

export function createTouchPhysics(getDeps) {
  let isDragging = false;
  let currentTouchBoneInfo = [];
  let releasingTouchBone = null;
  const appliedTouchOffsets = [];
  const smoothedTouchOffset = { bone: null, dx: 0, dy: 0 };
  let boundCanvas = null;

  const getPat2Physics = (activeCharacter) =>
    activeCharacter?._deps?.getCharacterInfo?.(activeCharacter.sid)?.pat2Physics ||
    null;

  const getPat1Physics = (activeCharacter) =>
    activeCharacter?._deps?.getCharacterInfo?.(activeCharacter.sid)?.pat1Physics ||
    null;

  const worldDeltaToLocal = (bone, wdx, wdy, skeleton) => {
    const p = bone.parent;
    const det = p ? p.a * p.d - p.b * p.c : 0;
    if (p && Math.abs(det) >= 1e-6) {
      return [(p.d * wdx - p.b * wdy) / det, (-p.c * wdx + p.a * wdy) / det];
    }
    return [wdx / (skeleton?.scaleX || 1), wdy / (skeleton?.scaleY || 1)];
  };

  const localDeltaToWorld = (bone, ldx, ldy, skeleton) => {
    const p = bone.parent;
    const det = p ? p.a * p.d - p.b * p.c : 0;
    if (p && Math.abs(det) >= 1e-6) {
      return [p.a * ldx + p.b * ldy, p.c * ldx + p.d * ldy];
    }
    return [ldx * (skeleton?.scaleX || 1), ldy * (skeleton?.scaleY || 1)];
  };

  const clearAppliedTouchOffset = () => {
    for (let i = appliedTouchOffsets.length - 1; i >= 0; i--) {
      const entry = appliedTouchOffsets[i];
      if (entry.bone) {
        entry.bone.x -= entry.dx;
        entry.bone.y -= entry.dy;
      }
    }
    appliedTouchOffsets.length = 0;
  };

  const applyPat2FollowBones = (activeCharacter, bone, dx, dy) => {
    const pat2Cfg = getPat2Physics(activeCharacter);
    const patterns = pat2Cfg?.followBones;
    const skeleton = activeCharacter?.spineStudent?.skeleton;
    const bones = skeleton?.bones;
    if (!Array.isArray(patterns) || patterns.length === 0 || !bones) return;

    const matchBone = (name) =>
      patterns.some((p) =>
        p.endsWith("*") ? name.startsWith(p.slice(0, -1)) : name === p,
      );

    const targets = [];
    const matched = new Set([bone]);
    for (const fb of bones) {
      if (fb !== bone && matchBone(fb.data.name)) {
        targets.push(fb);
        matched.add(fb);
      }
    }
    if (targets.length === 0) return;

    const [fwdx, fwdy] = localDeltaToWorld(bone, dx, dy, skeleton);
    for (const fb of targets) {
      let ancestor = fb.parent;
      let hasMatchedAncestor = false;
      while (ancestor) {
        if (matched.has(ancestor)) {
          hasMatchedAncestor = true;
          break;
        }
        ancestor = ancestor.parent;
      }
      if (hasMatchedAncestor) continue;
      const [fdx, fdy] = worldDeltaToLocal(fb, fwdx, fwdy, skeleton);
      fb.x += fdx;
      fb.y += fdy;
      appliedTouchOffsets.push({ bone: fb, dx: fdx, dy: fdy });
    }
  };

  const resetTouchState = () => {
    isDragging = false;
    clearAppliedTouchOffset();
    currentTouchBoneInfo = [];
    releasingTouchBone = null;
    smoothedTouchOffset.bone = null;
    smoothedTouchOffset.dx = 0;
    smoothedTouchOffset.dy = 0;
  };

  const stepSpring = (delta = 0) => {
    const safeDelta = Number.isFinite(delta) ? Math.max(0, delta) : 0;
    const deps = getDeps();
    if (deps.isDevPureMode()) return;
    const activeCharacter = deps.getActiveCharacter();
    const { width: rawW, height: rawH } = deps.getViewportSize();
    const windowOriginalWidth = Math.max(1, rawW || 0);
    const windowOriginalHeight = Math.max(1, rawH || 0);

    if (currentTouchBoneInfo.length > 0) {
      releasingTouchBone = null;
      const bone = currentTouchBoneInfo[0];
      const actionKey = currentTouchBoneInfo[4];
      let targetDx;
      let targetDy;
      if (actionKey === "cheek") {
        const sdx = currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x;
        const sdy = currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y;
        const scale = activeCharacter?.spineStudent?.cssScale || 1;
        let wdx = sdx / scale;
        let wdy = -sdy / scale;
        const centerBone =
          activeCharacter?.touchBoneMap?.look?.bone || bone.parent;
        const ox = centerBone ? bone.worldX - centerBone.worldX : 1;
        const oy = centerBone ? bone.worldY - centerBone.worldY : 0;
        const olen = Math.hypot(ox, oy);
        const ux = olen >= 1e-3 ? ox / olen : 1;
        const uy = olen >= 1e-3 ? oy / olen : 0;
        const maxPull = 55;
        const pull = clamp(wdx * ux + wdy * uy, 0, maxPull);
        wdx = ux * pull;
        wdy = uy * pull;
        const p = bone.parent;
        const det = p ? p.a * p.d - p.b * p.c : 0;
        if (p && Math.abs(det) >= 1e-6) {
          targetDx = (p.d * wdx - p.b * wdy) / det;
          targetDy = (-p.c * wdx + p.a * wdy) / det;
        } else {
          targetDx = wdx;
          targetDy = wdy;
        }
      } else if (actionKey === "look") {
        const lookClamp =
          activeCharacter?._deps?.getCharacterInfo?.(activeCharacter.sid)?.lookClamp;
        const lookScaleX = Number.isFinite(lookClamp?.scaleX) ? lookClamp.scaleX : 320;
        const lookScaleY = Number.isFinite(lookClamp?.scaleY) ? lookClamp.scaleY : 200;
        const lookMaxX = Number.isFinite(lookClamp?.maxX) ? lookClamp.maxX : 160;
        const lookMaxY = Number.isFinite(lookClamp?.maxY) ? lookClamp.maxY : 95;
        const wdx = clamp(
          ((currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x) * lookScaleX) /
            windowOriginalWidth,
          -lookMaxX,
          lookMaxX,
        );
        const wdy = clamp(
          (-(currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y) * lookScaleY) /
            windowOriginalHeight,
          -lookMaxY,
          lookMaxY,
        );
        [targetDx, targetDy] = worldDeltaToLocal(
          bone,
          wdx,
          wdy,
          activeCharacter?.spineStudent?.skeleton,
        );
      } else if (actionKey === "pat2" && getPat2Physics(activeCharacter)) {
        const pat2Cfg = getPat2Physics(activeCharacter);
        if (pat2Cfg.mode === "follow") {
          const scaleX = Number.isFinite(pat2Cfg.scaleX) ? pat2Cfg.scaleX : 1400;
          const scaleY = Number.isFinite(pat2Cfg.scaleY) ? pat2Cfg.scaleY : 900;
          const maxX = Number.isFinite(pat2Cfg.maxX) ? pat2Cfg.maxX : 650;
          const maxY = Number.isFinite(pat2Cfg.maxY) ? pat2Cfg.maxY : 420;
          const wdx = clamp(
            ((currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x) * scaleX) /
              windowOriginalWidth,
            -maxX,
            maxX,
          );
          const wdy = clamp(
            (-(currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y) * scaleY) /
              windowOriginalHeight,
            -maxY,
            maxY,
          );
          [targetDx, targetDy] = worldDeltaToLocal(
            bone,
            wdx,
            wdy,
            activeCharacter?.spineStudent?.skeleton,
          );
        } else {
          const scaleX = Number.isFinite(pat2Cfg.scaleX) ? pat2Cfg.scaleX : 200;
          const scaleY = Number.isFinite(pat2Cfg.scaleY) ? pat2Cfg.scaleY : 200;
          const maxX = Number.isFinite(pat2Cfg.maxX) ? pat2Cfg.maxX : 120;
          const maxY = Number.isFinite(pat2Cfg.maxY) ? pat2Cfg.maxY : 120;
          targetDy = -clamp(
            ((currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x) * scaleX) /
              windowOriginalWidth,
            -maxX,
            maxX,
          );
          targetDx = -clamp(
            ((currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y) * scaleY) /
              windowOriginalHeight,
            -maxY,
            maxY,
          );
        }
      } else if (
        (actionKey === "pat1" || actionKey === "pat") &&
        getPat1Physics(activeCharacter)
      ) {
        const pat1Cfg = getPat1Physics(activeCharacter);
        const scaleX = Number.isFinite(pat1Cfg.scaleX) ? pat1Cfg.scaleX : 320;
        const scaleY = Number.isFinite(pat1Cfg.scaleY) ? pat1Cfg.scaleY : 200;
        const maxX = Number.isFinite(pat1Cfg.maxX) ? pat1Cfg.maxX : 160;
        const maxY = Number.isFinite(pat1Cfg.maxY) ? pat1Cfg.maxY : 120;
        const minX = Number.isFinite(pat1Cfg.minX) ? pat1Cfg.minX : -maxX;
        const minY = Number.isFinite(pat1Cfg.minY) ? pat1Cfg.minY : -maxY;
        if (pat1Cfg.mode === "axis") {
          targetDy = -clamp(
            ((currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x) * scaleX) /
              windowOriginalWidth,
            minX,
            maxX,
          );
          targetDx = -clamp(
            ((currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y) * scaleY) /
              windowOriginalHeight,
            minY,
            maxY,
          );
        } else {
          const wdx = clamp(
            ((currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x) * scaleX) /
              windowOriginalWidth,
            minX,
            maxX,
          );
          const wdy = clamp(
            (-(currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y) * scaleY) /
              windowOriginalHeight,
            minY,
            maxY,
          );
          [targetDx, targetDy] = worldDeltaToLocal(
            bone,
            wdx,
            wdy,
            activeCharacter?.spineStudent?.skeleton,
          );
        }
      } else {
        const wdx = clamp(
          ((currentTouchBoneInfo[2] - currentTouchBoneInfo[1].x) * 320) /
            windowOriginalWidth,
          -160,
          160,
        );
        const wdy = clamp(
          (-(currentTouchBoneInfo[3] - currentTouchBoneInfo[1].y) * 200) /
            windowOriginalHeight,
          -120,
          120,
        );
        [targetDx, targetDy] = worldDeltaToLocal(
          bone,
          wdx,
          wdy,
          activeCharacter?.spineStudent?.skeleton,
        );
      }
      const prevDx =
        smoothedTouchOffset.bone === bone ? smoothedTouchOffset.dx : 0;
      const prevDy =
        smoothedTouchOffset.bone === bone ? smoothedTouchOffset.dy : 0;
      const alpha = 1 - Math.exp(-14 * safeDelta);
      const dx = prevDx + (targetDx - prevDx) * alpha;
      const dy = prevDy + (targetDy - prevDy) * alpha;
      bone.x += dx;
      bone.y += dy;
      appliedTouchOffsets.push({ bone, dx, dy });
      if (actionKey === "pat2") {
        applyPat2FollowBones(activeCharacter, bone, dx, dy);
      }
      smoothedTouchOffset.bone = bone;
      smoothedTouchOffset.dx = dx;
      smoothedTouchOffset.dy = dy;
    } else if (releasingTouchBone) {
      let done = false;
      if (releasingTouchBone.actionKey === "cheek") {
        const dt = Math.min(safeDelta, 0.05);
        const stiffness = 220;
        const damping = 14;
        const ax =
          -stiffness * releasingTouchBone.dx - damping * releasingTouchBone.vx;
        const ay =
          -stiffness * releasingTouchBone.dy - damping * releasingTouchBone.vy;
        releasingTouchBone.vx += ax * dt;
        releasingTouchBone.vy += ay * dt;
        releasingTouchBone.dx += releasingTouchBone.vx * dt;
        releasingTouchBone.dy += releasingTouchBone.vy * dt;
        done =
          Math.hypot(releasingTouchBone.dx, releasingTouchBone.dy) < 0.15 &&
          Math.hypot(releasingTouchBone.vx, releasingTouchBone.vy) < 1;
      } else {
        const factor = Math.exp(-12 * safeDelta);
        releasingTouchBone.dx *= factor;
        releasingTouchBone.dy *= factor;
        done = Math.hypot(releasingTouchBone.dx, releasingTouchBone.dy) < 0.1;
      }
      if (done) {
        releasingTouchBone = null;
        smoothedTouchOffset.bone = null;
        smoothedTouchOffset.dx = 0;
        smoothedTouchOffset.dy = 0;
      } else {
        const { bone, dx, dy } = releasingTouchBone;
        bone.x += dx;
        bone.y += dy;
        appliedTouchOffsets.push({ bone, dx, dy });
        if (releasingTouchBone.actionKey === "pat2") {
          applyPat2FollowBones(activeCharacter, bone, dx, dy);
        }
        smoothedTouchOffset.bone = bone;
        smoothedTouchOffset.dx = dx;
        smoothedTouchOffset.dy = dy;
      }
    }
  };

  const getCanvasPointerPos = (ev) => {
    const deps = getDeps();
    const canvas = deps.getCanvas();
    if (!canvas) {
      return { x: ev.clientX, y: ev.clientY };
    }
    const { width: windowOriginalWidth, height: windowOriginalHeight } =
      deps.getViewportSize();
    const rect = canvas.getBoundingClientRect();
    const scaleX = rect.width ? windowOriginalWidth / rect.width : 1;
    const scaleY = rect.height ? windowOriginalHeight / rect.height : 1;
    return {
      x: (ev.clientX - rect.left) * scaleX,
      y: (ev.clientY - rect.top) * scaleY,
    };
  };

  const isInteractionReady = () => {
    const deps = getDeps();
    if (deps.isDevPureMode()) return false;
    const activeCharacter = deps.getActiveCharacter();
    if (!activeCharacter || deps.isEditMode() || deps.getDisableTouchEvent())
      return false;
    if (!activeCharacter.hasStartedIdle || activeCharacter.isStartAnimPlaying)
      return false;
    const track0Name =
      activeCharacter.spineStudent?.state?.getCurrent(0)?.animation?.name || "";
    if (activeCharacter.idleAnimNames?.size > 0) {
      return activeCharacter.idleAnimNames.has(track0Name);
    }
    return track0Name.startsWith("Idle") && !track0Name.startsWith("Start_");
  };

  const setBonePosition = (ev) => {
    if (!isInteractionReady()) return;
    const deps = getDeps();
    const activeCharacter = deps.getActiveCharacter();
    const { x: pointx, y: pointy } = getCanvasPointerPos(ev);
    if (currentTouchBoneInfo.length > 0) {
      currentTouchBoneInfo[2] = pointx;
      currentTouchBoneInfo[3] = pointy;
      return;
    }

    const bounds = activeCharacter.touchBounds;
    let matchedOtherHitbox = false;

    Object.entries(activeCharacter.touchBoneMap).forEach(
      ([actionKey, value]) => {
        if (
          actionKey === "look" ||
          value == null ||
          !bounds[actionKey] ||
          matchedOtherHitbox
        )
          return;

        if (
          checkInBounds(
            pointx,
            pointy,
            value.point.x,
            value.point.y,
            bounds[actionKey][0],
            bounds[actionKey][1],
            bounds[actionKey][2] || 0,
            bounds[actionKey][3] || 0,
            bounds[actionKey][4] || 0,
          )
        ) {
          activeCharacter.stopIdleR();
          if (actionKey === "talk") {
            deps.setDisableTouchEvent(true);
            activeCharacter.spineTalkAnimationControl();
          } else {
            const isPat2Follow =
              actionKey === "pat2" &&
              getPat2Physics(activeCharacter)?.mode === "follow";
            const anchor =
              isPat2Follow &&
              value.point &&
              Number.isFinite(value.point.x) &&
              Number.isFinite(value.point.y)
                ? { x: value.point.x, y: value.point.y }
                : { x: pointx, y: pointy };
            currentTouchBoneInfo = [
              value.controlBone || value.bone,
              anchor,
              pointx,
              pointy,
              actionKey,
            ];
            activeCharacter.spineAnimationControl(actionKey, "main");
          }
          matchedOtherHitbox = true;
        }
      },
    );

    if (!matchedOtherHitbox && activeCharacter.touchBoneMap.look) {
      const lookEntry = activeCharacter.touchBoneMap.look;
      const anchor =
        lookEntry.point &&
        Number.isFinite(lookEntry.point.x) &&
        Number.isFinite(lookEntry.point.y)
          ? { x: lookEntry.point.x, y: lookEntry.point.y }
          : { x: pointx, y: pointy };
      activeCharacter.stopIdleR();
      currentTouchBoneInfo = [
        lookEntry.controlBone || lookEntry.bone,
        anchor,
        pointx,
        pointy,
        "look",
      ];
      activeCharacter.spineAnimationControl("look", "main");
    }
  };

  const onCanvasPointerDown = (e) => {
    if (!isInteractionReady()) return;
    releasingTouchBone = null;
    isDragging = true;
    setBonePosition(e);
  };

  const onCanvasPointerMove = (e) => {
    if (getDeps().isDevPureMode()) return;
    if (isDragging) setBonePosition(e);
  };

  const endTouchInteraction = () => {
    isDragging = false;
    const deps = getDeps();
    if (deps.isDevPureMode()) return;
    const activeCharacter = deps.getActiveCharacter();
    if (currentTouchBoneInfo.length > 0) {
      const bone = currentTouchBoneInfo[0];
      const primary = appliedTouchOffsets.find((e) => e.bone === bone);
      const dx = primary
        ? primary.dx
        : smoothedTouchOffset.bone === bone
          ? smoothedTouchOffset.dx
          : 0;
      const dy = primary
        ? primary.dy
        : smoothedTouchOffset.bone === bone
          ? smoothedTouchOffset.dy
          : 0;
      releasingTouchBone =
        bone && Math.hypot(dx, dy) >= 0.1
          ? { bone, dx, dy, vx: 0, vy: 0, actionKey: currentTouchBoneInfo[4] }
          : null;
      if (!releasingTouchBone) {
        smoothedTouchOffset.bone = null;
        smoothedTouchOffset.dx = 0;
        smoothedTouchOffset.dy = 0;
      }
      activeCharacter?.spineAnimationControl(currentTouchBoneInfo[4], "after");
      currentTouchBoneInfo = [];
      activeCharacter?.startIdleRTimer();
    }
  };

  const attachListeners = () => {
    isDragging = false;
    const canvas = getDeps().getCanvas();
    if (canvas) {
      canvas.addEventListener("pointerdown", onCanvasPointerDown);
      canvas.addEventListener("pointermove", onCanvasPointerMove);
      boundCanvas = canvas;
    }
    window.addEventListener("pointerup", endTouchInteraction);
    window.addEventListener("pointercancel", endTouchInteraction);
    window.addEventListener("blur", endTouchInteraction);
  };

  const detachListeners = () => {
    const canvas = boundCanvas || getDeps().getCanvas();
    if (canvas) {
      canvas.removeEventListener("pointerdown", onCanvasPointerDown);
      canvas.removeEventListener("pointermove", onCanvasPointerMove);
    }
    boundCanvas = null;
    window.removeEventListener("pointerup", endTouchInteraction);
    window.removeEventListener("pointercancel", endTouchInteraction);
    window.removeEventListener("blur", endTouchInteraction);
  };

  return {
    attachListeners,
    detachListeners,
    stepSpring,
    clearAppliedTouchOffset,
    resetTouchState,
    endTouchInteraction,
    getState: () => ({
      isDragging,
      currentTouchBoneInfo,
      releasingTouchBone,
      appliedTouchOffset: appliedTouchOffsets[0] || { bone: null, dx: 0, dy: 0 },
      appliedTouchOffsets,
      smoothedTouchOffset,
    }),
  };
}
