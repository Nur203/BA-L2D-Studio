#pragma once

#include <string>

inline std::string GetStudioUiHtml() {
  std::string html;
  html.reserve(300000);

  html += R"HTML(<!DOCTYPE html>
<html lang="en" data-theme="arona">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Shittim Chest Studio</title>
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;500;600&family=Outfit:wght@500;600;700&display=swap" rel="stylesheet">
<style>
  :root,
  html[data-theme="arona"] {
    --font-display: "Outfit", "Segoe UI Variable Display", "Segoe UI", sans-serif;
    --font-body: "IBM Plex Sans", "Segoe UI", system-ui, -apple-system, sans-serif;
    --sky-start: #d4eaff;
    --sky-end: #f7fbff;
    --accent: #1288f6;
    --accent-hover: #0a74da;
    --accent-text: #ffffff;
    --accent-soft: rgba(18, 136, 246, 0.13);
    --accent-ring: rgba(18, 136, 246, 0.36);
    --glass: rgba(247, 251, 255, 0.90);
    --glass-strong: rgba(252, 254, 255, 0.95);
    --glass-subtle: rgba(235, 246, 255, 0.78);
    --glass-card: rgba(255, 255, 255, 0.78);
    --glass-input: rgba(255, 255, 255, 0.88);
    --border: rgba(18, 136, 246, 0.16);
    --border-strong: rgba(18, 136, 246, 0.30);
    --spec-edge: rgba(255, 255, 255, 0.86);
    --shadow-panel: 0 18px 46px rgba(17, 58, 102, 0.16);
    --shadow-soft: 0 8px 22px rgba(17, 58, 102, 0.12);
    --text: #14263d;
    --text-soft: #415c7a;
    --muted: #627d9b;
    --live: #0d9668;
    --live-soft: rgba(13, 150, 104, 0.14);
    --danger: #d63b47;
    --danger-soft: rgba(214, 59, 71, 0.12);
    --scrim: linear-gradient(90deg, rgba(212, 234, 255, 0.05) 0%, rgba(212, 234, 255, 0.14) 38%, rgba(235, 246, 255, 0.44) 68%, rgba(247, 251, 255, 0.56) 100%);
    --halo-filter: none;
    --thumb-bg: rgba(212, 232, 250, 0.7);
    --scroll-track: rgba(18, 136, 246, 0.06);
    --scroll-thumb: rgba(18, 136, 246, 0.28);
    --card-min: 146px;
  }

  html[data-theme="plana"] {
    --sky-start: #0d0a16;
    --sky-end: #161026;
    --accent: #ec63b5;
    --accent-hover: #f472b6;
    --accent-text: #ffffff;
    --accent-soft: rgba(236, 99, 181, 0.18);
    --accent-ring: rgba(236, 99, 181, 0.42);
    --glass: rgba(17, 13, 29, 0.90);
    --glass-strong: rgba(22, 16, 38, 0.96);
    --glass-subtle: rgba(25, 19, 41, 0.76);
    --glass-card: rgba(31, 23, 52, 0.76);
    --glass-input: rgba(15, 11, 26, 0.86);
    --border: rgba(244, 114, 182, 0.20);
    --border-strong: rgba(244, 114, 182, 0.38);
    --spec-edge: rgba(249, 168, 212, 0.18);
    --shadow-panel: 0 22px 52px rgba(6, 3, 14, 0.58);
    --shadow-soft: 0 10px 26px rgba(6, 3, 14, 0.42);
    --text: #f5effb;
    --text-soft: #cbbcd8;
    --muted: #9685a8;
    --live: #34d399;
    --live-soft: rgba(52, 211, 153, 0.16);
    --danger: #fb7185;
    --danger-soft: rgba(251, 113, 133, 0.18);
    --scrim: linear-gradient(90deg, rgba(13, 10, 22, 0.08) 0%, rgba(13, 10, 22, 0.24) 38%, rgba(13, 10, 22, 0.52) 68%, rgba(22, 16, 38, 0.66) 100%);
    --thumb-bg: rgba(25, 19, 41, 0.88);
    --scroll-track: rgba(244, 114, 182, 0.07);
    --scroll-thumb: rgba(244, 114, 182, 0.32);
  }

  * { box-sizing: border-box; user-select: none; scrollbar-width: thin; scrollbar-color: var(--scroll-thumb) var(--scroll-track); }
  :focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
  html, body {
    margin: 0; padding: 0; width: 100%; height: 100%;
    background: transparent;
    color: var(--text);
    font-family: var(--font-body);
    font-size: 14px;
    line-height: 1.4;
    overflow: hidden;
  }

  ::-webkit-scrollbar { width: 7px; height: 7px; }
  ::-webkit-scrollbar-track { background: var(--scroll-track); }
  ::-webkit-scrollbar-thumb { background: var(--scroll-thumb); border-radius: 4px; }
  ::-webkit-scrollbar-thumb:hover { background: var(--accent); }

  /* Full-bleed Shittim Chest Classroom Backdrop */
  .backdrop {
    position: fixed; inset: 0; z-index: 0; overflow: hidden;
    background: linear-gradient(155deg, var(--sky-start), var(--sky-end));
  }
  .bg-static-sky,
  .bg-static-room,
  .spine-host,
  .bg-scrim {
    position: absolute; inset: 0;
  }
  .bg-static-sky {
    background: url("https://ba-studio.local/__ui/shittim/night_sky_clean.jpg") center top / cover no-repeat;
    opacity: 0;
    transition: opacity 0.28s ease;
  }
  html[data-theme="plana"] .bg-static-sky { opacity: 0.72; }
  .bg-static-room {
    background: url("https://ba-studio.local/__ui/shittim/shittim_day_bg.png") center 50% / cover no-repeat;
    transition: opacity 0.28s ease;
  }
  html[data-theme="plana"] .bg-static-room {
    background-image: url("https://ba-studio.local/__ui/shittim/shittim_night_bg.png");
  }
  .backdrop.live-active .bg-static-room,
  .backdrop.live-active .bg-static-sky { opacity: 0; }
  .spine-host { pointer-events: none; }
  .spine-host canvas {
    display: block; width: 100%; height: 100%;
  }
  .bg-scrim {
    background: var(--scrim);
    pointer-events: none;
    transition: opacity 280ms cubic-bezier(0.22, 1, 0.36, 1);
  }
  html.clean-ui .bg-scrim { opacity: 0; }
  html.clean-ui .topbar {
    opacity: 0;
    pointer-events: none;
    transform: translate3d(0, -100%, 0);
  }
  html.clean-ui .workspace-panel {
    position: absolute; top: 0; right: 0; bottom: 0;
    opacity: 0;
    pointer-events: none;
    transform: translate3d(calc(100% + 28px), 0, 0);
  }
  html.clean-ui .panel-resizer {
    position: absolute; top: 0; right: calc(var(--panel-w, 56vw) + 16px); bottom: 0;
    opacity: 0;
    pointer-events: none;
    transform: translate3d(calc(var(--panel-w, 56vw) + 28px), 0, 0);
  }
  html.clean-ui .panel-expand-tab {
    opacity: 0 !important;
    pointer-events: none !important;
    transform: translate3d(32px, -50%, 0) !important;
  }
  html.ui-transitioning .topbar,
  html.ui-transitioning .workspace-panel,
  html.ui-transitioning .panel-resizer,
  html.ui-transitioning .panel-expand-tab {
    will-change: transform, opacity;
  }
  html.hide-subtitles .speech-bubble { display: none !important; }
  .clean-ui-exit-zone {
    display: none; position: fixed; top: 0; right: 0; z-index: 60;
    padding: 14px 16px 28px 36px;
  }
  html.clean-ui .clean-ui-exit-zone { display: block; }
  .clean-ui-exit-btn {
    opacity: 0; transform: translateY(-4px);
    transition: opacity 0.2s ease, transform 0.2s ease, background 0.14s, border-color 0.14s;
    height: 32px; padding: 0 12px; border-radius: 999px;
    border: 1px solid var(--border-strong);
    background: var(--glass-strong); color: var(--text);
    font-family: var(--font-body); font-size: 12px; font-weight: 600;
    display: inline-flex; align-items: center; gap: 6px; cursor: pointer;
    box-shadow: 0 6px 18px rgba(0, 0, 0, 0.24);
  }
  .clean-ui-exit-zone:hover .clean-ui-exit-btn,
  .clean-ui-exit-btn:focus-visible { opacity: 0.94; transform: translateY(0); }
  .clean-ui-exit-btn:hover { border-color: var(--accent); color: var(--accent); }

  /* App Shell */
  .shell {
    position: relative; z-index: 1;
    display: flex; flex-direction: column;
    width: 100%; height: 100%;
  }

  /* Top Bar */
  .topbar {
    height: 54px; flex: 0 0 54px;
    padding: 0 18px;
    background: var(--glass-strong);
    border-bottom: 1px solid var(--border);
    box-shadow: inset 0 1px 0 var(--spec-edge);
    display: flex; align-items: center; justify-content: space-between; gap: 12px;
    z-index: 20;
    transition: transform 280ms cubic-bezier(0.22, 1, 0.36, 1), opacity 280ms cubic-bezier(0.22, 1, 0.36, 1);
    will-change: transform, opacity;
  }
  .brand {
    display: flex; align-items: center; gap: 9px; flex: 0 0 auto;
  }
  .shittim-logo {
    width: 24px; height: 24px; flex: 0 0 auto;
    overflow: visible;
    filter: drop-shadow(0 2px 6px rgba(18, 136, 246, 0.28));
    transition: filter 0.22s ease;
  }
  .shittim-logo .sc-shadow { fill: #5ce1ff; transition: fill 0.22s ease; }
  .shittim-logo .sc-main { fill: #1288f6; transition: fill 0.22s ease; }
  .shittim-logo .sc-fold { fill: #0c6fd1; transition: fill 0.22s ease; }
  html[data-theme="plana"] .shittim-logo {
    filter: drop-shadow(0 0 8px rgba(255, 110, 199, 0.42));
  }
  html[data-theme="plana"] .shittim-logo .sc-shadow { fill: #ff6ec7; }
  html[data-theme="plana"] .shittim-logo .sc-main { fill: #f7f9ff; }
  html[data-theme="plana"] .shittim-logo .sc-fold { fill: #ffd0ec; }
  .brand-title {
    font-family: var(--font-display);
    font-weight: 700; font-size: 16px; letter-spacing: -0.01em;
    color: var(--text);
  }

  /* Active Wallpaper Control Pill */
  .wp-pill {
    display: none; align-items: center; gap: 5px; flex-wrap: nowrap;
    min-width: 0; max-width: 500px; height: 34px;
    padding: 3px 5px 3px 11px;
    background: var(--live-soft);
    border: 1px solid rgba(16, 185, 129, 0.38);
    border-radius: 999px;
    box-shadow: 0 2px 10px rgba(13, 150, 104, 0.12), inset 0 1px 0 var(--spec-edge);
  }
  .wp-pill.active { display: inline-flex; }
  .wp-pill.paused {
    background: rgba(234, 179, 8, 0.12);
    border-color: rgba(234, 179, 8, 0.42);
    box-shadow: 0 2px 10px rgba(234, 179, 8, 0.12), inset 0 1px 0 var(--spec-edge);
  }
  .wp-dot {
    width: 7px; height: 7px; border-radius: 50%;
    background: var(--live); flex: 0 0 auto;
    box-shadow: 0 0 7px rgba(16, 185, 129, 0.72);
  }
  .wp-dot.paused { background: #eab308; box-shadow: 0 0 7px rgba(234, 179, 8, 0.65); }
  .wp-name {
    font-size: 12.5px; font-weight: 600; color: var(--text);
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
    max-width: 155px; margin-right: 3px;
  }
  .pill-btn {
    height: 24px; padding: 0 9px; border-radius: 999px;
    flex: 0 0 auto; white-space: nowrap;
    display: inline-flex; align-items: center; justify-content: center;
    border: 1px solid var(--border);
    background: var(--glass-strong); color: var(--text);
    font-family: var(--font-body); font-size: 11.5px; font-weight: 600;
    font-variant-numeric: tabular-nums; line-height: 1;
    cursor: pointer;
    transition: background 0.14s, border-color 0.14s, color 0.14s;
  }
  .pill-btn:hover { background: var(--glass-card); border-color: var(--accent); color: var(--accent); }
  .pill-btn.stop {
    color: var(--danger);
    background: rgba(239, 68, 68, 0.10);
    border-color: rgba(239, 68, 68, 0.34);
  }
  .pill-btn.stop:hover {
    background: rgba(239, 68, 68, 0.20);
    border-color: var(--danger);
    color: var(--danger);
  }

  .top-actions {
    display: flex; align-items: center; gap: 7px; flex: 0 0 auto;
  }

  /* Theme Switcher (Arona / Plana) */
  .theme-switch {
    display: inline-flex; align-items: center;
    padding: 2px; border-radius: 9px;
    background: var(--glass-subtle);
    border: 1px solid var(--border);
  }
  .theme-btn {
    height: 28px; padding: 0 10px; border: 0; border-radius: 7px;
    background: transparent; color: var(--text-soft);
    font-family: var(--font-body); font-size: 13px; font-weight: 500;
    display: inline-flex; align-items: center; gap: 5px;
    cursor: pointer; transition: background 0.14s, color 0.14s;
  }
  .theme-btn img {
    width: 17px; height: 11px; object-fit: contain;
  }
  .theme-btn[data-theme-pick="plana"] img {
    filter: hue-rotate(138deg) saturate(1.25) brightness(1.14);
  }
  .theme-btn.active {
    background: var(--glass-strong); color: var(--text);
    box-shadow: 0 1px 4px rgba(0, 0, 0, 0.12);
  }

  /* Live Classroom Toggle */
  .live-toggle {
    height: 32px; padding: 0 11px; border-radius: 9px;
    border: 1px solid var(--border);
    background: var(--glass-card); color: var(--text-soft);
    font-family: var(--font-body); font-size: 13px; font-weight: 500;
    display: inline-flex; align-items: center; gap: 7px;
    cursor: pointer; transition: border-color 0.14s, background 0.14s, color 0.14s;
  }
  .live-toggle:hover { border-color: var(--border-strong); color: var(--text); }
  .live-toggle.on {
    border-color: var(--accent);
    background: var(--accent-soft);
    color: var(--text);
  }
  .live-dot {
    width: 8px; height: 8px; border-radius: 50%;
    background: var(--muted); transition: background 0.14s;
  }
  .live-toggle.on .live-dot { background: var(--accent); }
  .live-fps {
    font-size: 12px; font-weight: 500;
    color: var(--accent);
    font-variant-numeric: tabular-nums;
    padding-left: 6px;
    border-left: 1px solid var(--border-strong);
  }
  .live-fps:empty { display: none; }
)HTML";

  html += R"HTML(
  /* Buttons & Form Controls */
  .btn {
    height: 32px; padding: 0 12px; border-radius: 9px;
    border: 1px solid var(--border);
    background: var(--glass-card); color: var(--text);
    font-family: var(--font-body); font-size: 13px; font-weight: 500;
    display: inline-flex; align-items: center; justify-content: center; gap: 6px;
    cursor: pointer; white-space: nowrap;
    transition: background 0.14s, border-color 0.14s, color 0.14s;
  }
  .btn:hover { background: var(--glass-strong); border-color: var(--border-strong); }
  .btn:disabled { opacity: 0.55; cursor: not-allowed; }
  .btn.active-tool {
    background: var(--accent-soft); border-color: var(--accent); color: var(--text);
  }
  .btn.hp-active {
    background: var(--accent); border-color: var(--accent); color: var(--accent-text);
    box-shadow: 0 2px 10px var(--accent-ring);
  }
  .btn.hp-active:hover { background: var(--accent-hover); border-color: var(--accent-hover); }
  .btn.danger {
    color: var(--danger); border-color: rgba(214, 59, 71, 0.28);
    background: var(--danger-soft);
  }
  .btn.danger:hover {
    background: var(--danger); color: #ffffff; border-color: var(--danger);
  }
  .btn.sm { height: 26px; padding: 0 9px; font-size: 12.5px; border-radius: 7px; }

  /* Blue Archive angled primary CTA (strictly for primary actions) */
  .btn-ba {
    height: 34px; padding: 0 16px; border-radius: 6px;
    border: 1px solid transparent;
    background: var(--accent); color: var(--accent-text);
    font-family: var(--font-display); font-size: 13.5px; font-weight: 600;
    transform: skewX(-8deg);
    display: inline-flex; align-items: center; justify-content: center;
    cursor: pointer; white-space: nowrap;
    box-shadow: 0 6px 16px var(--accent-ring);
    transition: background 0.14s, box-shadow 0.14s;
  }
  .btn-ba > span {
    transform: skewX(8deg);
    display: inline-flex; align-items: center; gap: 6px;
  }
  .btn-ba:hover { background: var(--accent-hover); }
  .btn-ba.live-stop {
    background: var(--live); color: #ffffff;
    box-shadow: 0 6px 16px rgba(13, 150, 104, 0.30);
  }
  .btn-ba.live-stop:hover { filter: brightness(1.06); }

  html[data-theme="plana"] { color-scheme: dark; }
  html[data-theme="arona"] { color-scheme: light; }
  .sel, select {
    appearance: none; -webkit-appearance: none;
    height: 32px; padding: 0 28px 0 10px; border-radius: 9px;
    border: 1px solid var(--border);
    background-color: var(--glass-input); color: var(--text);
    background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='12' viewBox='0 0 12 12'%3E%3Cpath d='M2.5 4.2L6 7.8l3.5-3.6' stroke='%238aa4c8' stroke-width='1.5' fill='none' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
    background-repeat: no-repeat; background-position: right 9px center;
    font-family: var(--font-body); font-size: 13px;
    outline: none; cursor: pointer;
  }
  .sel:focus, select:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-ring); }
  html[data-theme="plana"] select, html[data-theme="plana"] .sel {
    background-color: #161026; color: var(--text);
    background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='12' viewBox='0 0 12 12'%3E%3Cpath d='M2.5 4.2L6 7.8l3.5-3.6' stroke='%23d8b4fe' stroke-width='1.5' fill='none' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
    background-repeat: no-repeat; background-position: right 9px center;
  }
  html[data-theme="plana"] select option, html[data-theme="plana"] .sel option { background: #161026; color: #f5effb; }
  html[data-theme="arona"] select option, html[data-theme="arona"] .sel option { background: #f7fbff; color: #14263d; }

  /* Two-Column Workpage Split */
  .stage-layout {
    flex: 1; min-height: 0;
    display: flex; align-items: stretch;
    position: relative;
  }

  /* Left Classroom Stage */
  .classroom-stage {
    flex: 1; min-width: 0;
    position: relative;
    display: flex; flex-direction: column; justify-content: flex-end; align-items: center;
    padding: 18px 20px 26px;
    cursor: pointer;
    outline: none;
  }
  /* Floating Blue Archive Pill Speech Bubble */
  .speech-bubble {
    display: inline-flex; align-items: center; gap: 10px;
    max-width: min(460px, 92%);
    padding: 9px 16px 9px 11px;
    border-radius: 999px;
    background: var(--glass-strong);
    border: 1px solid var(--border-strong);
    box-shadow: var(--shadow-soft), inset 0 1px 0 var(--spec-edge);
    position: relative;
    pointer-events: auto;
    will-change: opacity;
    transition: opacity 0.24s ease-out, border-color 0.2s ease, box-shadow 0.2s ease;
  }
  .speech-bubble.is-hidden {
    opacity: 0 !important;
    pointer-events: none;
    transition: opacity 0.22s ease-in, border-color 0.2s ease, box-shadow 0.2s ease;
  }
  .speech-speaker {
    flex: 0 0 auto;
    padding: 3px 10px;
    border-radius: 999px;
    background: var(--accent-soft);
    font-family: var(--font-display);
    font-size: 12.5px; font-weight: 700;
    color: var(--accent);
    line-height: 1.25;
    transition: background 0.2s ease, color 0.2s ease;
  }
  .speech-bubble[data-speaker="arona"] {
    border-color: rgba(18, 136, 246, 0.34);
    box-shadow: var(--shadow-soft), 0 0 18px rgba(18, 136, 246, 0.14), inset 0 1px 0 var(--spec-edge);
  }
  .speech-bubble[data-speaker="arona"] .speech-speaker {
    background: rgba(18, 136, 246, 0.14);
    color: #1288f6;
  }
  html[data-theme="plana"] .speech-bubble[data-speaker="arona"] {
    border-color: rgba(56, 189, 248, 0.48);
    box-shadow: var(--shadow-soft), 0 0 20px rgba(18, 136, 246, 0.24), inset 0 1px 0 rgba(186, 230, 253, 0.24);
  }
  html[data-theme="plana"] .speech-bubble[data-speaker="arona"] .speech-speaker {
    background: rgba(56, 189, 248, 0.18);
    color: #56c2ff;
  }
  .speech-bubble[data-speaker="plana"] {
    border-color: rgba(236, 72, 153, 0.38);
    box-shadow: var(--shadow-soft), 0 0 18px rgba(236, 72, 153, 0.14), inset 0 1px 0 var(--spec-edge);
  }
  .speech-bubble[data-speaker="plana"] .speech-speaker {
    background: rgba(236, 72, 153, 0.15);
    color: #db2777;
  }
  html[data-theme="plana"] .speech-bubble[data-speaker="plana"] {
    border-color: rgba(255, 114, 198, 0.48);
    box-shadow: var(--shadow-soft), 0 0 20px rgba(255, 92, 184, 0.22), inset 0 1px 0 rgba(255, 196, 232, 0.22);
  }
  html[data-theme="plana"] .speech-bubble[data-speaker="plana"] .speech-speaker {
    background: rgba(255, 114, 198, 0.18);
    color: #ff80c8;
  }
  .speech-text {
    font-size: 13.5px; color: var(--text);
    margin: 0; line-height: 1.38;
  }
)HTML";

  html += R"HTML(  /* Authentic Blue Archive Comic White Speech Bubble (Workspace & _spr Close-Up) */
  html[data-subtitle-style="comic"] .speech-bubble {
    background: #ffffff !important;
    border: none !important;
    box-shadow: none !important;
    filter: drop-shadow(0 6px 18px rgba(15, 23, 42, 0.14));
    backdrop-filter: none;
    -webkit-backdrop-filter: none;
    color: #3a3f47;
    justify-content: center;
    text-align: center;
    z-index: 9;
  }
  html[data-subtitle-style="comic"] .speech-bubble:not(.is-hidden) {
    opacity: 0.92;
  }
  html[data-subtitle-style="comic"] .speech-bubble .speech-speaker {
    display: none;
  }
  html[data-subtitle-style="comic"] .speech-bubble .speech-text {
    font-family: "Segoe UI", "Malgun Gothic", "Noto Sans", sans-serif;
    color: #3a3f47;
    font-weight: 400;
    letter-spacing: -0.01em;
    text-align: center;
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="classroom"] {
    position: fixed;
    border-radius: 999px;
    padding: 11px 24px;
    min-width: 72px;
    max-width: 260px;
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="classroom"] .speech-text {
    font-size: 15.5px;
    line-height: 1.35;
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="classroom"][data-tail="right"]::after {
    content: "";
    position: absolute;
    left: calc(100% - 4px);
    top: 50%;
    transform: translateY(-50%);
    width: 0; height: 0;
    border-top: 7px solid transparent;
    border-bottom: 7px solid transparent;
    border-left: 13px solid #ffffff;
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="classroom"][data-tail="left"]::after {
    content: "";
    position: absolute;
    right: calc(100% - 4px);
    top: 50%;
    transform: translateY(-50%);
    width: 0; height: 0;
    border-top: 7px solid transparent;
    border-bottom: 7px solid transparent;
    border-right: 13px solid #ffffff;
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="closeup"] {
    position: fixed;
    border-radius: 999px;
    padding: 15px 38px;
    min-width: 320px;
    max-width: min(480px, 46vw);
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="closeup"] .speech-text {
    font-size: 20px;
    line-height: 1.38;
  }
  html[data-subtitle-style="comic"] .speech-bubble[data-bubble-mode="closeup"]::after {
    content: "";
    position: absolute;
    bottom: calc(100% - 2px);
    left: 11%;
    width: 20px;
    height: 16px;
    background: #ffffff;
    clip-path: polygon(86% 0%, 100% 100%, 0% 100%);
  }

  /* Drag-Resize Handle for Right Workspace Panel */
  .panel-resizer {
    flex: 0 0 14px; width: 14px;
    margin: 22px 0 24px;
    cursor: ew-resize;
    position: relative; z-index: 6;
    display: flex; align-items: center; justify-content: center;
    touch-action: none;
    transition: transform 280ms cubic-bezier(0.22, 1, 0.36, 1), opacity 280ms cubic-bezier(0.22, 1, 0.36, 1);
  }
  .panel-resizer::after {
    content: "";
    width: 3px; height: 92px; border-radius: 999px;
    background: var(--border-strong);
    opacity: 0.35;
    transition: opacity 0.16s, background 0.16s, height 0.16s;
  }
  .panel-resizer:hover::after,
  .panel-resizer.dragging::after {
    opacity: 0.9; background: var(--accent); height: 124px;
  }

  /* Right Memorial Lobby Workspace */
  .workspace-panel {
    flex: 0 0 auto;
    width: var(--panel-w, 56vw);
    min-width: 420px;
    max-width: min(76vw, calc(100vw - 366px));
    margin: 12px 16px 14px 0;
    border-radius: 16px;
    background: var(--glass);
    border: 1px solid var(--border);
    box-shadow: var(--shadow-panel), inset 0 1px 0 var(--spec-edge);
    display: flex; flex-direction: column; overflow: hidden;
    transition: transform 280ms cubic-bezier(0.22, 1, 0.36, 1), opacity 280ms cubic-bezier(0.22, 1, 0.36, 1);
    will-change: transform, opacity;
  }

  /* Collapsed Panel State & Restore Edge Tab */
  .stage-layout.panel-collapsed .workspace-panel {
    position: absolute; top: 0; right: 0; bottom: 0;
    opacity: 0;
    pointer-events: none;
    transform: translate3d(calc(100% + 28px), 0, 0);
  }
  .stage-layout.panel-collapsed .panel-resizer {
    position: absolute; top: 0; right: calc(var(--panel-w, 56vw) + 16px); bottom: 0;
    opacity: 0;
    pointer-events: none;
    transform: translate3d(calc(var(--panel-w, 56vw) + 28px), 0, 0);
  }
  .panel-collapse-btn {
    position: absolute; top: 50%; left: 50%; transform: translate(-50%, -50%);
    z-index: 8;
    width: 24px; height: 58px; border-radius: 999px;
    border: 1px solid var(--border-strong);
    background: var(--glass-strong);
    box-shadow: var(--shadow-soft), inset 0 1px 0 var(--spec-edge);
    color: var(--text-soft);
    display: inline-flex; align-items: center; justify-content: center;
    cursor: pointer;
    transition: transform 0.16s ease, background 0.16s, border-color 0.16s, color 0.16s, box-shadow 0.16s;
  }
  .panel-collapse-btn:hover {
    transform: translate(-50%, -50%) scale(1.06);
    background: var(--glass-strong);
    border-color: var(--accent);
    color: var(--accent);
    box-shadow: 0 6px 20px rgba(0, 0, 0, 0.28), 0 0 0 1px var(--accent), inset 0 1px 0 var(--spec-edge);
  }
  .panel-collapse-btn:active {
    transform: translate(-50%, -50%) scale(0.96);
  }
  .panel-expand-tab {
    display: inline-flex;
    position: absolute; right: 16px; top: 50%;
    transform: translate3d(28px, -50%, 0);
    opacity: 0;
    pointer-events: none;
    z-index: 8;
    padding: 11px 14px 11px 11px;
    border-radius: 999px;
    border: 1px solid var(--border-strong);
    background: var(--glass-strong);
    box-shadow: var(--shadow-soft), inset 0 1px 0 var(--spec-edge);
    color: var(--text);
    font-family: var(--font-display); font-size: 13px; font-weight: 600;
    align-items: center; gap: 6px;
    cursor: pointer;
    transition: transform 280ms cubic-bezier(0.22, 1, 0.36, 1), opacity 280ms cubic-bezier(0.22, 1, 0.36, 1), background 0.16s, border-color 0.16s, color 0.16s, box-shadow 0.16s;
  }
  .stage-layout.panel-collapsed .panel-expand-tab {
    opacity: 1;
    pointer-events: auto;
    transform: translate3d(0, -50%, 0);
  }
  .stage-layout.panel-collapsed .panel-expand-tab:hover {
    transform: translate3d(-2px, -50%, 0);
    border-color: var(--accent); color: var(--accent);
    box-shadow: 0 8px 22px rgba(0, 0, 0, 0.28), 0 0 0 1px var(--accent), inset 0 1px 0 var(--spec-edge);
  }

  /* Selected Lobby Hero Strip */
  .selected-hero {
    flex: 0 0 auto;
    position: relative;
    padding: 15px 16px;
    background: linear-gradient(180deg, var(--glass-subtle) 0%, transparent 100%);
    border-bottom: 1px solid var(--border);
  }
  .hero-empty {
    font-size: 13.5px; color: var(--text-soft);
    padding: 14px 6px;
  }
  .hero-row {
    display: flex; align-items: center; gap: 14px;
  }
  .hero-thumb {
    width: 78px; height: 78px; flex: 0 0 78px;
    border-radius: 13px; overflow: hidden;
    background: var(--thumb-bg);
    border: 1px solid var(--border-strong);
    box-shadow: 0 6px 18px rgba(0, 0, 0, 0.22);
    display: flex; align-items: center; justify-content: center;
  }
  .hero-thumb img { width: 100%; height: 100%; object-fit: cover; display: block; }
  .hero-info {
    flex: 1; min-width: 0;
    display: flex; flex-direction: column; gap: 7px;
  }
  .hero-title-row {
    display: flex; flex-direction: column; gap: 5px; min-width: 0;
  }
  .hero-title {
    margin: 0;
    font-family: var(--font-display);
    font-size: 17.5px; font-weight: 700; letter-spacing: -0.01em; color: var(--text);
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .hero-meta {
    display: flex; align-items: center; gap: 6px; flex-wrap: wrap;
    font-size: 11.5px; color: var(--text-soft);
    font-variant-numeric: tabular-nums;
  }
  .meta-chip {
    display: inline-flex; align-items: center; gap: 4px;
    padding: 2px 8px; border-radius: 6px;
    background: var(--glass-card);
    border: 1px solid var(--border);
    max-width: 190px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .meta-chip b { color: var(--muted); font-weight: 500; }
  .hero-actions {
    display: flex; align-items: center; gap: 6px; flex-wrap: wrap;
    margin-top: 1px;
  }
  .hero-actions .btn, .hero-actions .btn-ba {
    height: 30px; font-size: 12.5px; padding: 0 11px;
  }

  /* Filter & Search Toolbar */
  .roster-toolbar {
    flex: 0 0 auto;
    padding: 9px 16px;
    background: var(--glass-subtle);
    border-bottom: 1px solid var(--border);
    display: flex; align-items: center; gap: 8px; flex-wrap: wrap;
  }
  .search-wrap {
    position: relative; flex: 1 1 180px; min-width: 150px; max-width: 280px;
  }
  .search-wrap input {
    width: 100%; height: 31px;
    padding: 0 28px 0 31px;
    border-radius: 9px;
    border: 1px solid var(--border);
    background: var(--glass-input); color: var(--text);
    font-family: var(--font-body); font-size: 13px;
    outline: none; user-select: text;
    transition: border-color 0.14s, box-shadow 0.14s;
  }
  .search-wrap input:focus {
    border-color: var(--accent);
    box-shadow: 0 0 0 3px var(--accent-soft);
  }
  .search-wrap input::placeholder { color: var(--muted); }
  .search-ico {
    position: absolute; left: 10px; top: 50%; transform: translateY(-50%);
    color: var(--muted); pointer-events: none; display: flex;
  }
  .search-clear {
    position: absolute; right: 7px; top: 50%; transform: translateY(-50%);
    border: 0; background: transparent; color: var(--muted);
    font-size: 16px; line-height: 1; padding: 2px 4px;
    cursor: pointer; display: none;
  }
  .search-clear.show { display: block; }

  .filter-group {
    display: inline-flex; align-items: center;
    padding: 2px; border-radius: 9px;
    background: var(--glass-card);
    border: 1px solid var(--border);
    gap: 2px;
  }
  .filter-btn {
    height: 25px; padding: 0 10px; border-radius: 7px;
    border: 0; background: transparent; color: var(--text-soft);
    font-family: var(--font-body); font-size: 12.5px; font-weight: 500;
    cursor: pointer; transition: background 0.14s, color 0.14s;
  }
  .filter-btn:hover { color: var(--text); }
  .filter-btn.active {
    background: var(--accent-soft); color: var(--accent); font-weight: 600;
  }

  .toolbar-right {
    margin-left: auto;
    display: flex; align-items: center; gap: 7px;
  }
  .density-group {
    display: inline-flex; border-radius: 9px; overflow: hidden;
    border: 1px solid var(--border); background: var(--glass-card);
  }
  .dens-btn {
    width: 28px; height: 30px; border: 0;
    background: transparent; color: var(--text-soft);
    font-family: var(--font-body); font-size: 12.5px; font-weight: 600;
    cursor: pointer;
  }
  .dens-btn + .dens-btn { border-left: 1px solid var(--border); }
  .dens-btn.active { background: var(--accent-soft); color: var(--accent); }
)HTML";

  html += R"HTML(
  /* Workspace Body: Roster Grid + Compact Settings Drawer */
  .workspace-body {
    flex: 1; min-height: 0;
    display: flex; position: relative; overflow: hidden;
  }
  .grid-pane {
    flex: 1; min-width: 0;
    overflow-y: auto; padding: 12px 16px 16px;
  }
  .grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(var(--card-min), 1fr));
    gap: 10px;
  }

  /* Lobby Card */
  .card {
    position: relative;
    aspect-ratio: 1 / 1;
    border-radius: 13px; overflow: hidden;
    background: var(--thumb-bg);
    border: 1.5px solid var(--border);
    box-shadow: 0 3px 10px rgba(0, 0, 0, 0.14);
    cursor: pointer;
    transition: transform 160ms cubic-bezier(0.22, 1, 0.36, 1), box-shadow 160ms ease, border-color 160ms ease;
  }
  #charGrid .card {
    content-visibility: auto;
    contain-intrinsic-size: auto 185px;
    contain: layout style paint;
  }
  .card:hover {
    transform: translate3d(0, -2px, 0);
    border-color: var(--border-strong);
    box-shadow: 0 6px 16px rgba(0, 0, 0, 0.22);
  }
  .card.selected {
    border: 2px solid var(--accent);
    box-shadow: 0 0 0 3px var(--accent-soft), 0 8px 20px rgba(0, 0, 0, 0.24);
  }
  .card img {
    width: 100%; height: 100%; object-fit: cover; display: block;
  }
  .thumb-fallback {
    width: 100%; height: 100%;
    display: flex; align-items: center; justify-content: center;
    background: linear-gradient(145deg, var(--glass-subtle) 0%, var(--thumb-bg) 100%);
    color: var(--muted); opacity: 0.45;
  }
  .thumb-fallback svg { width: 34%; height: 34%; }
  .badge-live {
    position: absolute; top: 8px; left: 8px;
    padding: 2px 8px; border-radius: 999px;
    background: var(--live); color: #ffffff;
    font-size: 11px; font-weight: 700; letter-spacing: 0.02em;
    box-shadow: 0 2px 8px rgba(0, 0, 0, 0.32);
  }
  .badge-builtin {
    position: absolute; top: 8px; right: 8px;
    padding: 2px 8px; border-radius: 999px;
    background: rgba(18, 136, 246, 0.86); color: #ffffff;
    font-size: 10.5px; font-weight: 700; letter-spacing: 0.02em;
    box-shadow: 0 2px 8px rgba(0, 0, 0, 0.30);
    backdrop-filter: blur(6px);
  }
  .badge-builtin.plana {
    background: rgba(214, 92, 168, 0.88);
  }
  .ctx-menu.ctx-shittim [data-lobby-only] { display: none; }
  .shittim-drawer-box {
    display: flex; flex-direction: column; gap: 10px;
    padding: 4px 0;
  }
  .shittim-drawer-actions {
    display: flex; flex-direction: column; gap: 8px;
  }
  .shittim-drawer-hint {
    margin: 2px 0 0;
    color: var(--text-soft);
    font-size: 12.5px;
    line-height: 1.5;
  }
  .card-caption {
    position: absolute; left: 0; right: 0; bottom: 0;
    padding: 26px 10px 8px;
    background: linear-gradient(180deg, rgba(8, 14, 24, 0) 0%, rgba(8, 14, 24, 0.88) 100%);
    color: #f4f8ff;
    font-size: 12.5px; font-weight: 600;
    text-shadow: 0 1px 3px rgba(0, 0, 0, 0.55);
    white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .empty-state {
    grid-column: 1 / -1;
    padding: 40px 20px; text-align: center;
    color: var(--text-soft);
  }
  .empty-state h3 {
    margin: 0 0 6px; font-family: var(--font-display); font-size: 16px; color: var(--text);
  }

  /* Compact Inspector Drawer */
  @keyframes uiPaneIn {
    from { opacity: 0; transform: translate3d(0, 4px, 0); }
    to { opacity: 1; transform: translate3d(0, 0, 0); }
  }
  @keyframes uiDrawerIn {
    from { opacity: 0; transform: translate3d(14px, 0, 0); }
    to { opacity: 1; transform: translate3d(0, 0, 0); }
  }
  @keyframes uiModalIn {
    from { opacity: 0; transform: translate3d(0, 8px, 0) scale(0.98); }
    to { opacity: 1; transform: translate3d(0, 0, 0) scale(1); }
  }
  @keyframes uiBackdropIn {
    from { opacity: 0; }
    to { opacity: 1; }
  }
  .inspector-drawer {
    width: 308px; flex: 0 0 308px;
    border-left: 1px solid var(--border);
    background: var(--glass-strong);
    display: flex; flex-direction: column;
    overflow: hidden;
    transition: transform 280ms cubic-bezier(0.22, 1, 0.36, 1), opacity 220ms ease;
    animation: uiDrawerIn 200ms cubic-bezier(0.22, 1, 0.36, 1);
  }
  .inspector-drawer.closed { display: none; content-visibility: auto; }
  .drawer-head {
    flex: 0 0 auto;
    padding: 11px 14px;
    border-bottom: 1px solid var(--border);
    display: flex; align-items: center; justify-content: space-between; gap: 8px;
  }
  .drawer-title {
    margin: 0; font-family: var(--font-display);
    font-size: 14.5px; font-weight: 600; color: var(--text);
  }
  .drawer-head-actions {
    display: flex; align-items: center; gap: 6px;
  }
  .reset-link {
    border: 0; background: transparent; color: var(--accent);
    font-family: var(--font-body); font-size: 12.5px; font-weight: 500;
    cursor: pointer; padding: 3px 6px; border-radius: 6px;
  }
  .reset-link:hover { background: var(--accent-soft); }
  .icon-close {
    width: 26px; height: 26px; border-radius: 7px;
    border: 1px solid var(--border); background: transparent; color: var(--text-soft);
    font-size: 16px; line-height: 1; cursor: pointer;
    display: inline-flex; align-items: center; justify-content: center;
  }
  .icon-close:hover { color: var(--text); border-color: var(--border-strong); }

  .drawer-scroll {
    flex: 1; overflow-y: auto; padding: 12px 14px 16px;
  }
  .prop-list { display: flex; flex-direction: column; gap: 11px; }
  .prop-section {
    margin-top: 10px; padding-bottom: 5px;
    border-bottom: 1px solid var(--border);
    font-family: var(--font-display); font-size: 11px; font-weight: 700;
    letter-spacing: 0.06em; text-transform: uppercase;
    color: var(--accent);
  }
  .prop-section:first-child { margin-top: 0; }
  .prop-note {
    font-size: 12px; color: var(--muted); line-height: 1.4;
    padding: 2px 0;
  }
  .prop-row-inline {
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
    padding: 2px 0;
  }
  .prop-row { display: flex; flex-direction: column; gap: 4px; }
  .prop-label {
    font-size: 13px; color: var(--text);
    overflow: hidden; text-overflow: ellipsis;
  }
  .slider-row {
    display: flex; align-items: center; gap: 8px;
  }
  .prop-range {
    flex: 1; min-width: 0; accent-color: var(--accent); cursor: pointer;
  }
  .prop-val {
    min-width: 44px; text-align: right;
    font-size: 12.5px; color: var(--text-soft);
    font-variant-numeric: tabular-nums;
    cursor: text; border-radius: 5px; padding: 1px 5px;
    transition: background-color .12s ease, color .12s ease;
  }
  .prop-val:hover, .dt-val:hover {
    background: var(--accent-soft); color: var(--accent);
  }
  .inline-val-input {
    width: 60px; height: 22px; padding: 0 6px; box-sizing: border-box;
    border-radius: 5px; border: 1px solid var(--accent);
    background: var(--glass-strong); color: var(--text);
    font-family: ui-monospace, "Cascadia Mono", Consolas, monospace;
    font-size: 12px; text-align: right; font-variant-numeric: tabular-nums;
    outline: none; box-shadow: 0 0 0 2px var(--accent-soft);
  }
  .we-check input[type="checkbox"] {
    width: 17px; height: 17px; accent-color: var(--accent); cursor: pointer;
  }
  .color-wrap { display: flex; align-items: center; gap: 8px; }
  .prop-color {
    width: 30px; height: 24px; padding: 0; border-radius: 6px;
    border: 1px solid var(--border-strong); background: transparent; cursor: pointer;
  }

  /* Context Menu */
  .ctx-menu {
    position: fixed; z-index: 9000; min-width: 196px;
    padding: 5px;
    border-radius: 11px;
    background: var(--glass-strong);
    border: 1px solid var(--border-strong);
    box-shadow: var(--shadow-panel);
    display: none;
  }
  .ctx-menu.open { display: block; }
  .ctx-item {
    position: relative;
    padding: 7px 10px; border-radius: 7px;
    display: flex; align-items: center; gap: 9px;
    font-size: 13.5px; color: var(--text);
    cursor: pointer;
  }
  .ctx-item:hover { background: var(--accent-soft); }
  .ctx-item.danger { color: var(--danger); }
  .ctx-item.danger:hover { background: var(--danger-soft); }
  .ctx-ico { width: 15px; display: inline-flex; justify-content: center; opacity: 0.82; }
  .ctx-sep { height: 1px; background: var(--border); margin: 4px 6px; }
  .ctx-arrow { margin-left: auto; font-size: 11px; color: var(--muted); }
  .ctx-sub {
    position: absolute; top: -5px; left: calc(100% + 4px);
    min-width: 156px; padding: 5px; border-radius: 10px;
    background: var(--glass-strong);
    border: 1px solid var(--border-strong);
    box-shadow: var(--shadow-panel);
    display: none;
  }
  .ctx-sub.left { left: auto; right: calc(100% + 4px); }
  .ctx-item:hover > .ctx-sub { display: block; }
  .ctx-check { width: 14px; display: inline-block; color: var(--accent); font-weight: 700; }

  /* Modals */
  .modal-backdrop {
    position: fixed; inset: 0; z-index: 9200;
    background: rgba(8, 14, 24, 0.64);
    display: none; content-visibility: auto; align-items: center; justify-content: center; padding: 18px;
  }
  .modal-backdrop.open { display: flex; content-visibility: visible; animation: uiBackdropIn 180ms ease; }
  .modal-backdrop.open .modal { animation: uiModalIn 200ms cubic-bezier(0.22, 1, 0.36, 1); }
  #workspacePanel.settings-active > .selected-hero,
  #workspacePanel.settings-active > .roster-toolbar,
  #workspacePanel.settings-active > .workspace-body { display: none !important; }
  .settings-view { display: none; content-visibility: auto; flex-direction: column; flex: 1; min-height: 0; overflow: hidden; }
  #workspacePanel.settings-active > .settings-view { display: flex; content-visibility: visible; animation: uiPaneIn 180ms cubic-bezier(0.22, 1, 0.36, 1); }
  #settingsPaneGeneral:not(.is-hidden), #settingsPaneDevtools:not(.is-hidden) { animation: uiPaneIn 180ms cubic-bezier(0.22, 1, 0.36, 1); }
  .settings-view .modal-body, .settings-view .dt-body { flex: 1; min-height: 0; overflow-y: auto; }
  #btnCloseToTray.is-hidden, #settingsPaneDevtools.is-hidden, #settingsPaneGeneral.is-hidden, #settingsFootGeneral.is-hidden { display: none !important; }
  .modal {
    width: 100%; max-width: 460px; max-height: 90vh;
    border-radius: 14px; overflow: hidden;
    background: var(--glass-strong);
    border: 1px solid var(--border-strong);
    box-shadow: var(--shadow-panel);
    display: flex; flex-direction: column;
  }
  .modal.wide { max-width: 560px; }
  .modal-head {
    padding: 13px 16px; border-bottom: 1px solid var(--border);
    display: flex; align-items: center; justify-content: space-between;
  }
  .modal-head h3 {
    margin: 0; font-family: var(--font-display); font-size: 16px; font-weight: 700;
  }
  .modal-close {
    border: 0; background: transparent; color: var(--text-soft);
    font-size: 20px; line-height: 1; cursor: pointer; padding: 2px 6px; border-radius: 6px;
  }
  .modal-close:hover { background: var(--accent-soft); color: var(--text); }
  .modal-body {
    padding: 14px 16px; overflow-y: auto;
    display: flex; flex-direction: column; gap: 11px;
  }
  .modal-foot {
    padding: 11px 16px; border-top: 1px solid var(--border);
    display: flex; justify-content: flex-end; gap: 8px;
  }
  .field { display: flex; flex-direction: column; gap: 5px; }
  .field label { font-size: 12.5px; font-weight: 500; color: var(--text-soft); }
  .field input, .field select {
    height: 34px; padding: 0 10px; border-radius: 8px;
    border: 1px solid var(--border);
    background-color: var(--glass-input); color: var(--text);
    font-family: var(--font-body); font-size: 13.5px;
    outline: none; user-select: text;
  }
  .field select { padding-right: 28px; }
  .field input:focus, .field select:focus { border-color: var(--accent); }
  .field-row { display: flex; gap: 7px; }
  .field-row input { flex: 1; min-width: 0; }
  .field-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
  .imp-tabs {
    display: flex; gap: 6px; padding: 3px; border-radius: 9px;
    background: var(--glass-subtle); border: 1px solid var(--border);
  }
  .imp-tab {
    flex: 1; height: 30px; border: 0; border-radius: 7px;
    background: transparent; color: var(--text-soft);
    font-family: var(--font-body); font-size: 13px; font-weight: 500;
    cursor: pointer;
  }
  .imp-tab.active { background: var(--glass-strong); color: var(--text); }
  .imp-log {
    display: none; max-height: 150px; overflow-y: auto;
    padding: 9px 10px; border-radius: 8px;
    background: var(--glass-input); color: var(--text);
    border: 1px solid var(--border);
    font-size: 12px; line-height: 1.45; white-space: pre-wrap; user-select: text;
  }
  .imp-log.show { display: block; }
  .modal-err { color: var(--danger); font-size: 13px; min-height: 16px; }
  .confirm-text { margin: 0; font-size: 14px; color: var(--text); }
  .confirm-sub { margin: 0; font-size: 13px; color: var(--text-soft); word-break: break-all; }
)HTML";

  html += R"HTML(  /* Hitbox Overlay & DevTools Controls */
  .hitbox-overlay {
    position: fixed; inset: 0; z-index: 4; pointer-events: none; display: none;
  }
  .hitbox-overlay.show { display: block; }
  .hb-box {
    position: absolute; border-radius: 10px;
    border: 2px dashed var(--accent);
    background: var(--accent-soft);
    box-shadow: inset 0 0 0 1px rgba(255, 255, 255, 0.28);
  }
  .hb-box.talk {
    border-color: var(--live);
    background: var(--live-soft);
  }
  .hb-tag {
    position: absolute; top: 4px; left: 6px;
    padding: 1px 7px; border-radius: 999px;
    background: var(--glass-strong); color: var(--text);
    font-family: var(--font-display); font-size: 11px; font-weight: 600;
    border: 1px solid var(--border-strong);
  }

  .devtools-btn {
    width: 32px; height: 32px; padding: 0; border-radius: 9px;
    border: 1px solid var(--border);
    background: var(--glass-card); color: var(--text-soft);
    display: inline-flex; align-items: center; justify-content: center;
    cursor: pointer; transition: background 0.14s, border-color 0.14s, color 0.14s;
  }
  .devtools-btn:hover { background: var(--glass-strong); border-color: var(--border-strong); color: var(--text); }
  .devtools-btn.on { border-color: var(--accent); background: var(--accent-soft); color: var(--accent); }
  .devtools-btn.has-update { position: relative; }
  .devtools-btn.has-update::after {
    content: ""; position: absolute; top: 4px; right: 4px;
    width: 7px; height: 7px; border-radius: 50%;
    background: var(--accent); box-shadow: 0 0 0 2px var(--glass-card);
  }
  .update-pill {
    height: 30px; padding: 0 11px; border-radius: 999px;
    border: 1px solid var(--accent); background: var(--accent-soft); color: var(--accent);
    font-family: var(--font-display); font-size: 12px; font-weight: 600;
    display: inline-flex; align-items: center; gap: 6px; cursor: pointer;
    transition: background 0.14s, transform 0.14s;
  }
  .update-pill:hover { background: var(--accent); color: #fff; }
  .update-pill.is-hidden { display: none; }
  .dt-badge {
    padding: 2px 8px; border-radius: 999px;
    background: var(--accent-soft); color: var(--accent);
    font-family: var(--font-display); font-size: 12px; font-weight: 600;
  }
  .dt-tabs {
    flex: 0 0 auto; display: flex; gap: 4px; padding: 8px 12px;
    border-bottom: 1px solid var(--border); background: var(--glass-subtle);
  }
  .dt-tab {
    flex: 1; height: 29px; border-radius: 8px; border: 1px solid transparent;
    background: transparent; color: var(--text-soft);
    font-family: var(--font-body); font-size: 12.5px; font-weight: 500;
    cursor: pointer; transition: background 0.14s, color 0.14s, border-color 0.14s;
  }
  .dt-tab:hover { color: var(--text); }
  .dt-tab.active {
    background: var(--glass-strong); color: var(--accent);
    border-color: var(--border-strong);
  }
  .dt-body { flex: 1; overflow-y: auto; padding: 12px 14px; display: flex; flex-direction: column; gap: 10px; }
  .dt-pane { display: none; flex-direction: column; gap: 10px; }
  .dt-pane.active { display: flex; animation: uiPaneIn 180ms cubic-bezier(0.22, 1, 0.36, 1); }
  .dt-sec {
    margin-top: 4px; padding-bottom: 4px; border-bottom: 1px solid var(--border);
    font-family: var(--font-display); font-size: 12.5px; font-weight: 600; color: var(--text-soft);
  }
  .dt-sec:first-child { margin-top: 0; }
  .dt-row { display: flex; align-items: center; justify-content: space-between; gap: 10px; }
  .dt-slider { display: flex; flex-direction: column; gap: 3px; }
  .dt-slider-head { display: flex; align-items: center; justify-content: space-between; font-size: 12.5px; color: var(--text); }
  .dt-val { font-size: 12px; color: var(--text-soft); font-variant-numeric: tabular-nums; cursor: text; border-radius: 5px; padding: 1px 5px; transition: background-color .12s ease, color .12s ease; }
  .dt-grid2 { display: grid; grid-template-columns: 1fr 1fr; gap: 8px 10px; }
  .dt-expr-grid { display: grid; grid-template-columns: repeat(6, 1fr); gap: 5px; }
  .dt-expr-btn {
    height: 28px; border-radius: 7px; border: 1px solid var(--border);
    background: var(--glass-card); color: var(--text);
    font-family: var(--font-body); font-size: 12px; font-weight: 500;
    font-variant-numeric: tabular-nums; cursor: pointer;
  }
  .dt-expr-btn:hover { border-color: var(--border-strong); background: var(--glass-strong); }
  .dt-expr-btn.active { border-color: var(--accent); background: var(--accent); color: var(--accent-text); }
  .dt-anim-grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 6px; }
  .dt-talk-list { display: flex; flex-direction: column; gap: 8px; }
  .dt-talk-card {
    padding: 8px; border-radius: 10px;
    border: 1px solid var(--border); background: var(--glass-card);
    display: flex; flex-direction: column; gap: 6px;
  }
  .dt-talk-top { display: flex; gap: 6px; align-items: center; }
  .dt-talk-top select { flex: 1; min-width: 0; height: 27px; font-size: 12px; padding: 0 6px; }
  .dt-talk-top select.dt-expr-sel { flex: 0 0 64px; }
  .dt-talk-bot { display: flex; gap: 6px; align-items: center; }
  .dt-input {
    flex: 1; min-width: 0; height: 28px; padding: 0 8px; border-radius: 7px;
    border: 1px solid var(--border); background: var(--glass-input); color: var(--text);
    font-family: var(--font-body); font-size: 12.5px; outline: none; user-select: text;
  }
  .dt-input:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-ring); }
  .dt-foot {
    flex: 0 0 auto; padding: 9px 12px; border-top: 1px solid var(--border);
    background: var(--glass-subtle); display: flex; flex-wrap: wrap; gap: 6px; align-items: center;
  }
  .dt-note { font-size: 12px; color: var(--muted); }
)HTML";

  html += R"HTML(  /* Toast Notifications */
  .toast-stack {
    position: fixed; right: 18px; bottom: 18px; z-index: 9500;
    display: flex; flex-direction: column; gap: 8px; pointer-events: none;
  }
  .toast {
    pointer-events: auto;
    min-width: 240px; max-width: 390px;
    padding: 10px 14px; border-radius: 10px;
    background: var(--glass-strong);
    border: 1px solid var(--border-strong);
    border-left: 4px solid var(--accent);
    box-shadow: var(--shadow-soft);
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
    font-size: 13.5px; color: var(--text);
  }
  .toast.success, .toast.ok { border-left-color: var(--live); }
  .toast.error { border-left-color: var(--danger); }

  /* Responsive single-column collapse below 960px */
  @media (max-width: 960px) {
    .topbar { height: auto; min-height: 52px; padding: 8px 12px; flex-wrap: wrap; }
    .stage-layout { flex-direction: column; }
    .classroom-stage {
      flex: 0 0 112px; max-width: none; min-width: 0;
      padding: 10px 14px;
    }
    .speech-bubble { max-width: 100%; padding: 8px 13px 8px 10px; }
    .panel-resizer, .panel-collapse-btn, .panel-expand-tab { display: none !important; }
    .workspace-panel {
      width: auto !important; min-width: 0; max-width: none; flex: 1;
      margin: 0 12px 12px;
    }
    .selected-hero { padding: 14px 16px; }
    .inspector-drawer {
      position: absolute; top: 0; right: 0; bottom: 0; z-index: 10;
      box-shadow: var(--shadow-panel);
    }
  }

  @media (prefers-reduced-motion: reduce) {
    *, *::before, *::after {
      transition: none !important;
      animation: none !important;
    }
  }

  /* Blue Archive 2-Stage Vertical Squash Transition Overlay (Arona & Plana) */
  #ba-transition-root {
    position: fixed;
    inset: 0;
    z-index: 99999;
    pointer-events: none;
    visibility: hidden;
    overflow: hidden;
    user-select: none;
    -webkit-user-select: none;
    contain: strict;
  }
  #ba-transition-root.ba-active {
    visibility: visible;
    pointer-events: auto;
  }
  #ba-stage {
    position: absolute;
    inset: 0;
    transform-origin: 50% 50%;
    will-change: transform, opacity;
    overflow: hidden;
  }
  #ba-canvas {
    position: absolute;
    inset: 0;
    width: 100%;
    height: 100%;
    display: block;
  }
  #ba-slit-glow {
    position: absolute;
    inset: 0;
    pointer-events: none;
    opacity: 0;
    will-change: opacity;
    background: linear-gradient(180deg, rgba(146,214,255,0.92) 0%, rgba(255,255,255,1) 46%, rgba(235,249,255,1) 54%, rgba(168,224,255,0.92) 100%);
  }
  #ba-logo-layer {
    position: absolute;
    inset: 0;
    display: grid;
    place-items: center;
    pointer-events: none;
  }
  #ba-logo-wrap {
    width: min(47vh, 64vw);
    height: min(47vh, 64vw);
    transform-origin: 50% 50%;
    will-change: transform, opacity;
    opacity: 0;
    display: grid;
    place-items: center;
  }
  #ba-logo-svg {
    width: 100%;
    height: 100%;
    overflow: visible;
    display: block;
  }
  #ba-halo-group, #ba-s-group {
    will-change: opacity;
  }
  body.is-booting {
    background: transparent !important;
  }
  body.is-booting .backdrop,
  body.is-booting .shell {
    opacity: 0 !important;
    visibility: hidden !important;
    pointer-events: none !important;
  }
  #ba-click-fx-host {
    position: fixed;
    inset: 0;
    width: 100%;
    height: 100%;
    pointer-events: none;
    overflow: hidden;
    z-index: 9500;
  }
  #btnImport { position: relative; }
  .imp-warn-badge {
    position: absolute;
    top: -6px;
    right: -6px;
    width: 18px;
    height: 18px;
    padding: 0;
    display: inline-flex;
    align-items: center;
    justify-content: center;
    border-radius: 999px;
    background: #f59e0b;
    color: #111827;
    box-shadow: 0 2px 6px rgba(0, 0, 0, 0.35);
    border: 1.5px solid rgba(255, 255, 255, 0.9);
    pointer-events: none;
  }
  .imp-warn-badge svg,
  .imp-tools-icon svg {
    display: block;
    flex-shrink: 0;
  }
  .imp-warn-badge.is-hidden { display: none; }
  .imp-tools-row.is-warning {
    background: rgba(245, 158, 11, 0.14) !important;
    border-color: rgba(245, 158, 11, 0.55) !important;
  }
  .imp-tools-row.is-ready {
    background: rgba(16, 185, 129, 0.10) !important;
    border-color: rgba(16, 185, 129, 0.40) !important;
  }
  .imp-tools-icon {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    width: 20px;
    height: 20px;
    border-radius: 999px;
    font-size: 12px;
    font-weight: 800;
    flex-shrink: 0;
    background: #f59e0b;
    color: #111827;
  }
  .imp-tools-row.is-ready .imp-tools-icon {
    background: #10b981;
    color: #ffffff;
  }
  .tool-status-badge {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    margin-left: 6px;
    padding: 0 6px;
    height: 16px;
    border-radius: 999px;
    font-size: 10.5px;
    font-weight: 700;
    line-height: 16px;
    vertical-align: middle;
  }
  .tool-status-badge.is-missing {
    background: rgba(245, 158, 11, 0.2);
    color: #d97706;
    border: 1px solid rgba(245, 158, 11, 0.45);
  }
  .tool-status-badge.is-ok {
    background: rgba(16, 185, 129, 0.16);
    color: #059669;
    border: 1px solid rgba(16, 185, 129, 0.35);
  }
  html[data-theme="plana"] .tool-status-badge.is-missing { color: #fbbf24; }
  html[data-theme="plana"] .tool-status-badge.is-ok { color: #34d399; }
  @keyframes updPulse { 0% { transform: translateX(-100%); } 100% { transform: translateX(260%); } }
  .upd-prog-indet { width: 38% !important; transition: none !important; animation: updPulse 1.15s ease-in-out infinite; }
</style>
</head>
)HTML";

  html += R"HTML(<body class="is-booting">
<div id="ba-click-fx-host" aria-hidden="true"></div>
<div id="ba-transition-root" class="ba-active" aria-hidden="true">
  <div id="ba-stage">
    <canvas id="ba-canvas"></canvas>
    <div id="ba-slit-glow"></div>
    <div id="ba-logo-layer">
      <div id="ba-logo-wrap">
        <svg id="ba-logo-svg" viewBox="0 0 240 240" xmlns="http://www.w3.org/2000/svg">
          <defs>
            <filter id="ba-halo-glow" x="-30%" y="-30%" width="160%" height="160%">
              <feGaussianBlur in="SourceGraphic" stdDeviation="4.0" result="blur"/>
              <feMerge>
                <feMergeNode in="blur"/>
                <feMergeNode in="SourceGraphic"/>
              </feMerge>
            </filter>
            <filter id="ba-s-glow" x="-20%" y="-20%" width="140%" height="140%">
              <feDropShadow dx="0" dy="0" stdDeviation="1.8" flood-color="#ffffff" flood-opacity="0.58"/>
              <feDropShadow id="ba-s-glow-flood" dx="0" dy="0" stdDeviation="5.5" flood-color="#7cd0ff" flood-opacity="0.28"/>
            </filter>
            <linearGradient id="ba-halo-grad" x1="15%" y1="10%" x2="85%" y2="90%">
              <stop id="ba-halo-stop-0" offset="0%" stop-color="#8ed8ff" stop-opacity="0.92"/>
              <stop id="ba-halo-stop-1" offset="50%" stop-color="#dff6ff" stop-opacity="0.96"/>
              <stop id="ba-halo-stop-2" offset="100%" stop-color="#76ceff" stop-opacity="0.92"/>
            </linearGradient>
          </defs>
          <g id="ba-halo-group" opacity="0">
            <circle id="ba-halo-aura" cx="120" cy="120" r="106" fill="none" stroke="#8ed8ff" stroke-opacity="0.24" stroke-width="16" filter="url(#ba-halo-glow)"/>
            <circle cx="120" cy="120" r="106" fill="none" stroke="url(#ba-halo-grad)" stroke-width="11"/>
          </g>
          <g id="ba-s-group" filter="url(#ba-s-glow)" opacity="0">
            <polygon fill="#ffffff" points="88.25,37.50 151.75,37.50 166.24,62.60 73.76,62.60"/>
            <polygon fill="#ffffff" points="136.00,65.20 167.51,65.20 151.75,92.50"/>
            <polygon fill="#ffffff" points="104.12,65.20 135.24,119.10 119.36,146.60 88.25,92.70"/>
            <polygon fill="#ffffff" points="136.52,121.30 167.63,175.00 151.75,202.50 88.25,202.50 72.37,175.00 88.25,147.50 104.12,175.00 135.88,175.00 120.64,148.80"/>
          </g>
        </svg>
      </div>
    </div>
  </div>
</div>

<div class="backdrop" id="backdrop">
  <div class="bg-static-sky"></div>
  <div class="bg-static-room"></div>
  <div class="spine-host" id="spineHost"></div>
  <div class="bg-scrim"></div>
</div>

<div class="shell">
  <header class="topbar">
    <div class="brand">
      <svg class="shittim-logo" viewBox="24 24 192 192" aria-hidden="true">
        <g class="sc-shadow" transform="translate(7.5 3.0)">
          <polygon points="88.25,37.50 151.75,37.50 166.24,62.60 73.76,62.60"/>
          <polygon points="136.00,65.20 167.51,65.20 151.75,92.50"/>
          <polygon points="104.12,65.20 135.24,119.10 119.36,146.60 88.25,92.70"/>
          <polygon points="136.52,121.30 167.63,175.00 151.75,202.50 88.25,202.50 72.37,175.00 88.25,147.50 104.12,175.00 135.88,175.00 120.64,148.80"/>
        </g>
        <polygon class="sc-main" points="88.25,37.50 151.75,37.50 166.24,62.60 73.76,62.60"/>
        <polygon class="sc-fold" points="136.00,65.20 167.51,65.20 151.75,92.50"/>
        <polygon class="sc-main" points="104.12,65.20 135.24,119.10 119.36,146.60 88.25,92.70"/>
        <polygon class="sc-main" points="136.52,121.30 167.63,175.00 151.75,202.50 88.25,202.50 72.37,175.00 88.25,147.50 104.12,175.00 135.88,175.00 120.64,148.80"/>
      </svg>
      <span class="brand-title">Shittim Chest Studio</span>
    </div>

    <div id="wpPill" class="wp-pill">
      <span id="wpDot" class="wp-dot"></span>
      <span id="wpName" class="wp-name">Active wallpaper</span>
      <button id="wpPauseBtn" class="pill-btn" title="Pause or resume wallpaper">Pause</button>
      <button id="wpMuteBtn" class="pill-btn" title="Mute or unmute audio">Mute</button>
      <button id="wpFpsBtn" class="pill-btn" title="Cycle FPS cap">30 FPS</button>
      <button id="wpStopBtn" class="pill-btn stop" title="Stop desktop wallpaper">Stop</button>
    </div>
)HTML";
  html += R"HTML(
    <div class="top-actions">
      <div class="theme-switch" role="group" aria-label="Classroom theme">
        <button type="button" class="theme-btn active" data-theme-pick="arona">
          <img src="https://ba-studio.local/__ui/shittim/arona_halo_2d.png" alt="">
          <span>Arona</span>
        </button>
        <button type="button" class="theme-btn" data-theme-pick="plana">
          <img src="https://ba-studio.local/__ui/shittim/arona_halo_2d.png" alt="">
          <span>Plana</span>
        </button>
      </div>


      <button type="button" id="btnShittimBgm" class="devtools-btn on" aria-pressed="true" title="Toggle Shittim Chest BGM" aria-label="Toggle Shittim Chest BGM">
        <svg width="15" height="15" viewBox="0 0 16 16" fill="none" aria-hidden="true"><path d="M6.2 12.2a1.8 1.8 0 1 1-1.8-1.8c.32 0 .62.08.88.22V4.3l6.5-1.4v6.7a1.8 1.8 0 1 1-1.8-1.8c.32 0 .62.08.88.22V4.75l-4.66 1v6.45z" fill="currentColor"/></svg>
      </button>

      <button type="button" id="btnCleanUi" class="devtools-btn" title="Clean classroom mode (H)" aria-label="Clean classroom mode">
        <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M1 12s4-7 11-7 11 7 11 7-4 7-11 7-11-7-11-7z"/><circle cx="12" cy="12" r="3"/></svg>
      </button>
      <button type="button" id="btnRefresh" class="devtools-btn" title="Rescan library" aria-label="Refresh library">
        <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M21 12a9 9 0 1 1-2.64-6.36"/><polyline points="21 3 21 9 15 9"/></svg>
      </button>
      <button type="button" id="btnUpdatePill" class="update-pill is-hidden" title="New app update available — click to open Settings">Update available</button>
      <button type="button" id="btnSettings" class="devtools-btn" title="Shittim Chest Settings (Alt+D for DevTools)" aria-label="Shittim Chest Settings">
        <svg width="15" height="15" viewBox="0 0 16 16" fill="none"><path d="M6.65 1.8h2.7l.35 1.72c.42.14.82.34 1.18.6l1.66-.58 1.35 2.34-1.31 1.14c.05.32.08.65.08.98s-.03.66-.08.98l1.31 1.14-1.35 2.34-1.66-.58c-.36.26-.76.46-1.18.6l-.35 1.72h-2.7l-.35-1.72a4.6 4.6 0 0 1-1.18-.6l-1.66.58-1.35-2.34 1.31-1.14A5.7 5.7 0 0 1 3.34 8c0-.33.03-.66.08-.98L2.11 5.88l1.35-2.34 1.66.58c.36-.26.76-.46 1.18-.6l.35-1.72z" stroke="currentColor" stroke-width="1.3" stroke-linejoin="round"/><circle cx="8" cy="8" r="2.1" stroke="currentColor" stroke-width="1.3"/></svg>
      </button>

      <button type="button" id="btnImport" class="btn-ba"><span>Import character</span><span id="btnImportWarn" class="imp-warn-badge is-hidden" title="BAAD or AssetStudio.CLI not installed"><svg width="11" height="11" viewBox="0 0 12 12" aria-hidden="true"><rect x="5.05" y="1.65" width="1.9" height="5.25" rx="0.95" fill="currentColor"/><circle cx="6" cy="9.3" r="1.05" fill="currentColor"/></svg></span></button>
      <button type="button" id="btnCloseToTray" class="devtools-btn is-hidden" title="Close to system tray" aria-label="Close to system tray" style="border-color:var(--danger-soft);color:var(--danger);">
        <svg width="14" height="14" viewBox="0 0 16 16" fill="none" aria-hidden="true"><path d="M3.5 3.5l9 9M12.5 3.5l-9 9" stroke="currentColor" stroke-width="1.7" stroke-linecap="round"/></svg>
      </button>
    </div>
  </header>

  <main class="stage-layout" id="stageLayout">
    <section class="classroom-stage" id="stageInteract" role="button" tabindex="0" aria-label="Interact with assistant">
      <div class="speech-bubble is-hidden" id="speechBubble" data-speaker="arona">
        <span class="speech-speaker" id="speechSpeaker">Arona</span>
        <p class="speech-text" id="speechText"></p>
      </div>
    </section>

    <div class="panel-resizer" id="panelResizer" role="separator" aria-orientation="vertical" aria-label="Resize workspace panel" title="Drag to resize workspace">
      <button type="button" id="btnCollapsePanel" class="panel-collapse-btn" title="Hide workspace panel" aria-label="Hide workspace panel">
        <svg width="14" height="14" viewBox="0 0 16 16" fill="none"><path d="M6 3.5L10.5 8L6 12.5" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>
      </button>
    </div>

    <section class="workspace-panel" id="workspacePanel">
      <div class="selected-hero">
        <div class="hero-empty" id="heroEmpty">Select a Memorial Lobby below to set it as your desktop wallpaper or preview &amp; edit it.</div>
        <div class="hero-row" id="heroBody" style="display:none;">
          <div class="hero-thumb" id="heroPreview"></div>
          <div class="hero-info">
            <div class="hero-title-row">
              <h2 class="hero-title" id="heroTitle"></h2>
            </div>
            <div class="hero-actions">
              <button type="button" id="btnWallpaper" class="btn-ba"><span>Use as wallpaper</span></button>
              <button type="button" id="btnStudio" class="btn">Preview &amp; edit</button>
              <button type="button" id="btnToggleInspector" class="btn" title="Configure this wallpaper's settings">Wallpaper settings</button>
            </div>
          </div>
        </div>
      </div>

      <div class="roster-toolbar">
        <div class="search-wrap">
          <span class="search-ico" aria-hidden="true"><svg width="14" height="14" viewBox="0 0 16 16" fill="none"><circle cx="7" cy="7" r="5" stroke="currentColor" stroke-width="1.6"/><path d="M11 11L14.5 14.5" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"/></svg></span>
          <input id="searchInput" type="text" placeholder="Search lobbies" autocomplete="off">
          <button type="button" id="searchClear" class="search-clear" title="Clear search">&times;</button>
        </div>

        <div class="filter-group">
          <button type="button" class="filter-btn active" data-filter="all">All</button>
          <button type="button" class="filter-btn" data-filter="workshop">Workshop</button>
          <button type="button" class="filter-btn" data-filter="live">Live</button>
        </div>

        <div class="toolbar-right">
          <select id="sortSelect" class="sel" title="Sort lobbies">
            <option value="title-asc">Name A–Z</option>
            <option value="title-desc">Name Z–A</option>
            <option value="workshop">Workshop first</option>
            <option value="sid">SID</option>
          </select>
          <div class="density-group">
            <button type="button" class="dens-btn" data-dens="sm" title="Small icons">S</button>
            <button type="button" class="dens-btn active" data-dens="md" title="Medium icons">M</button>
            <button type="button" class="dens-btn" data-dens="lg" title="Large icons">L</button>
          </div>
        </div>
      </div>

      <div class="workspace-body">
        <div class="grid-pane" id="gridPane">
          <div class="grid" id="charGrid"></div>
        </div>

        <aside class="inspector-drawer closed" id="inspectorDrawer">
          <div class="drawer-head">
            <h3 class="drawer-title">Wallpaper settings</h3>
            <div class="drawer-head-actions">
              <button type="button" id="btnResetProps" class="reset-link">Reset defaults</button>
              <button type="button" id="btnCloseDrawer" class="icon-close" title="Close settings">&times;</button>
            </div>
          </div>
          <div class="drawer-scroll">
            <div class="prop-list" id="propList"></div>
          </div>
        </aside>
      </div>
    </section>

    <button type="button" id="btnExpandPanel" class="panel-expand-tab" title="Show workspace panel" aria-label="Show workspace panel">
      <svg width="14" height="14" viewBox="0 0 16 16" fill="none"><path d="M10 3.5L5.5 8L10 12.5" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>
      <span>Lobbies</span>
    </button>
  </main>
</div>

<div class="clean-ui-exit-zone" id="cleanUiExitZone">
  <button type="button" class="clean-ui-exit-btn" id="btnExitCleanUi" title="Show Shittim Chest UI (H or Esc)">
    <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M1 12s4-7 11-7 11 7 11 7-4 7-11 7-11-7-11-7z"/><circle cx="12" cy="12" r="3"/></svg>
    <span>Show UI (H)</span>
  </button>
</div>

<!-- Right-Click Context Menu -->
<div class="ctx-menu" id="ctxMenu">
  <div class="ctx-item" id="ctxToggleWp">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path d="M2 2.5A1.5 1.5 0 0 1 3.5 1h9A1.5 1.5 0 0 1 14 2.5v7A1.5 1.5 0 0 1 12.5 11H9v2h2.5a.5.5 0 0 1 0 1h-7a.5.5 0 0 1 0-1H7v-2H3.5A1.5 1.5 0 0 1 2 9.5v-7zm1.5-.5a.5.5 0 0 0-.5.5v7a.5.5 0 0 0 .5.5h9a.5.5 0 0 0 .5-.5v-7a.5.5 0 0 0-.5-.5h-9z"/></svg></span>
    <span id="ctxToggleWpLabel">Use as wallpaper</span>
  </div>
  <div class="ctx-item" id="ctxOpenStudio">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path d="M12.146.146a.5.5 0 0 1 .708 0l3 3a.5.5 0 0 1 0 .708l-10 10a.5.5 0 0 1-.168.11l-5 2a.5.5 0 0 1-.65-.65l2-5a.5.5 0 0 1 .11-.168l10-10z"/></svg></span>
    <span id="ctxOpenStudioLabel">Preview &amp; edit</span>
  </div>
  <div class="ctx-sep" data-lobby-only="1"></div>
  <div class="ctx-item" id="ctxOpenFolder" data-lobby-only="1">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path d="M1 3.5A1.5 1.5 0 0 1 2.5 2h3.172a1.5 1.5 0 0 1 1.06.44l.829.828A.5.5 0 0 0 7.914 3.4H13.5A1.5 1.5 0 0 1 15 4.9v7.6a1.5 1.5 0 0 1-1.5 1.5h-11A1.5 1.5 0 0 1 1 12.5v-9z"/></svg></span>
    <span>Open folder</span>
  </div>
  <div class="ctx-item" id="ctxExportWe" data-lobby-only="1">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path d="M8.5 1.5a.5.5 0 0 0-1 0v6.793L5.354 6.146a.5.5 0 1 0-.708.708l3 3a.5.5 0 0 0 .708 0l3-3a.5.5 0 0 0-.708-.708L8.5 8.293V1.5z"/><path d="M2 10.5a.5.5 0 0 1 .5.5v2a1 1 0 0 0 1 1h9a1 1 0 0 0 1-1v-2a.5.5 0 0 1 1 0v2a2 2 0 0 1-2 2h-9a2 2 0 0 1-2-2v-2a.5.5 0 0 1 .5-.5z"/></svg></span>
    <span>Export WE</span>
  </div>
  <div class="ctx-sep" data-lobby-only="1"></div>
  <div class="ctx-item" id="ctxResetProps" data-lobby-only="1">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path fill-rule="evenodd" d="M8 3a5 5 0 1 0 4.546 2.914.5.5 0 0 1 .908-.417A6 6 0 1 1 8 2v1z"/><path d="M8 4.466V.534a.25.25 0 0 1 .41-.192l2.36 1.966c.12.1.12.284 0 .384L8.41 4.658A.25.25 0 0 1 8 4.466z"/></svg></span>
    <span>Reset settings</span>
  </div>
  <div class="ctx-sep"></div>
  <div class="ctx-item" id="ctxViewParent">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path d="M1 2.5A1.5 1.5 0 0 1 2.5 1h3A1.5 1.5 0 0 1 7 2.5v3A1.5 1.5 0 0 1 5.5 7h-3A1.5 1.5 0 0 1 1 5.5v-3zm8 0A1.5 1.5 0 0 1 10.5 1h3A1.5 1.5 0 0 1 15 2.5v3A1.5 1.5 0 0 1 13.5 7h-3A1.5 1.5 0 0 1 9 5.5v-3zm-8 8A1.5 1.5 0 0 1 2.5 9h3A1.5 1.5 0 0 1 7 10.5v3A1.5 1.5 0 0 1 5.5 15h-3A1.5 1.5 0 0 1 1 13.5v-3zm8 0A1.5 1.5 0 0 1 10.5 9h3a1.5 1.5 0 0 1 1.5 1.5v3a1.5 1.5 0 0 1-1.5 1.5h-3A1.5 1.5 0 0 1 9 13.5v-3z"/></svg></span>
    <span>View</span>
    <span class="ctx-arrow">&#9656;</span>
    <div class="ctx-sub" id="ctxViewSub">
      <div class="ctx-item" data-ctx-dens="sm"><span class="ctx-check" data-chk="sm"></span>Small icons</div>
      <div class="ctx-item" data-ctx-dens="md"><span class="ctx-check" data-chk="md"></span>Medium icons</div>
      <div class="ctx-item" data-ctx-dens="lg"><span class="ctx-check" data-chk="lg"></span>Large icons</div>
    </div>
  </div>
  <div class="ctx-sep" data-lobby-only="1"></div>
  <div class="ctx-item danger" id="ctxDeleteWp" data-lobby-only="1">
    <span class="ctx-ico"><svg viewBox="0 0 16 16" fill="currentColor" width="14" height="14"><path d="M5.5 5.5A.5.5 0 0 1 6 6v6a.5.5 0 0 1-1 0V6a.5.5 0 0 1 .5-.5zm2.5 0a.5.5 0 0 1 .5.5v6a.5.5 0 0 1-1 0V6a.5.5 0 0 1 .5-.5zm3 .5a.5.5 0 0 0-1 0v6a.5.5 0 0 0 1 0V6z"/><path fill-rule="evenodd" d="M14.5 3a1 1 0 0 1-1 1H13v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V4h-.5a1 1 0 0 1-1-1V2a1 1 0 0 1 1-1H6a1 1 0 0 1 1-1h2a1 1 0 0 1 1 1h3.5a1 1 0 0 1 1 1v1zM4.118 4 4 4.059V13a1 1 0 0 0 1 1h6a1 1 0 0 0 1-1V4.059L11.882 4H4.118zM2.5 3V2h11v1h-11z"/></svg></span>
    <span>Delete</span>
  </div>
</div>
)HTML";

  html += R"HTML(<!-- Export WE Modal -->
<div class="modal-backdrop" id="exportModal">
  <div class="modal">
    <div class="modal-head">
      <h3>Export to Wallpaper Engine</h3>
      <button type="button" class="modal-close" data-close="exportModal">&times;</button>
    </div>
    <div class="modal-body">
      <div class="field">
        <label>Folder name under myprojects</label>
        <input id="expFolder" type="text" autocomplete="off">
      </div>
      <div class="field">
        <label>Title</label>
        <input id="expTitle" type="text" autocomplete="off">
      </div>
      <div class="field">
        <label>Optional preview image</label>
        <div class="field-row">
          <input id="expPreview" type="text" placeholder="Keep existing preview" autocomplete="off">
          <button type="button" id="expBrowse" class="btn">Browse</button>
        </div>
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Preserve existing workshopid</span>
        <label class="we-check">
          <input id="expPreserve" type="checkbox" checked>
        </label>
      </div>
      <div class="modal-err" id="expErr"></div>
    </div>
    <div class="modal-foot">
      <button type="button" class="btn" data-close="exportModal">Cancel</button>
      <button type="button" id="expSubmit" class="btn active-tool">Export WE</button>
    </div>
  </div>
</div>

<!-- Import Character Modal -->
<div class="modal-backdrop" id="importModal">
  <div class="modal wide">
    <div class="modal-head">
      <h3>Import character</h3>
      <button type="button" class="modal-close" data-close="importModal">&times;</button>
    </div>
    <div class="modal-body">
      <div class="imp-tabs">
        <button type="button" class="imp-tab active" data-imp-mode="extract">Auto extract (BAAD + AssetStudio)</button>
        <button type="button" class="imp-tab" data-imp-mode="raw">Raw folder (manual)</button>
      </div>

      <div id="impExtractPane" style="display:flex;flex-direction:column;gap:10px;">
        <div id="impToolsAutoRow" class="field-row imp-tools-row is-warning" style="justify-content:space-between;align-items:center;padding:8px 10px;border-radius:10px;background:var(--surface-soft, rgba(18,138,250,0.08));border:1px solid var(--border);gap:10px;">
          <div style="display:flex;align-items:center;gap:8px;min-width:0;">
            <span id="impToolsIcon" class="imp-tools-icon" aria-hidden="true">!</span>
            <div id="impToolsMsg" style="font-size:12px;color:var(--text);line-height:1.35;"><b>BAAD &amp; AssetStudio.CLI</b> are not installed yet. Click <b>Download tools</b> to fetch the latest official releases automatically.</div>
          </div>
          <button type="button" id="impDownloadTools" class="btn" style="white-space:nowrap;flex-shrink:0;">Download tools</button>
        </div>
        <div id="impPresetWrap" class="field" style="display:none;">
          <div class="field-row" style="justify-content:space-between;align-items:center;gap:8px;">
            <label style="margin:0;">Curated preset (optional) <span id="impPresetCount" style="font-weight:400;color:var(--text-muted);"></span></label>
            <div style="display:inline-flex;align-items:center;gap:6px;flex-shrink:0;">
              <button type="button" id="impSyncPresets" class="btn" style="padding:4px 10px;font-size:12px;white-space:nowrap;">Sync presets</button>
              <button type="button" id="impDownloadAllPresets" class="btn" style="padding:4px 10px;font-size:12px;white-space:nowrap;">Download all presets</button>
            </div>
          </div>
          <div class="field-row" style="gap:6px;">
            <input id="impPresetSearch" type="text" placeholder="Filter presets..." autocomplete="off" style="max-width:155px;">
            <select id="impPresetSelect" style="flex:1;min-width:0;"><option value="">-- Manual (no preset) --</option></select>
          </div>
          <div id="impPresetHint" style="font-size:11.5px;color:var(--text-muted);margin-top:3px;display:none;"></div>
        </div>
        <div class="field">
          <label id="impBaadLabel"><span id="impBaadLabelText">BAAD folder (baad.exe and baax.exe)</span><span id="impBaadStatus" class="tool-status-badge is-missing">! Missing</span></label>
          <div class="field-row">
            <input id="impBaadDir" type="text" placeholder="Locate folder containing baad.exe and baax.exe" autocomplete="off">
            <button type="button" id="impBrowseBaad" class="btn">Browse</button>
          </div>
        </div>
        <div class="field">
          <label id="impCliLabel"><span id="impCliLabelText">AssetStudio CLI (AssetStudio.CLI.exe)</span><span id="impCliStatus" class="tool-status-badge is-missing">! Missing</span></label>
          <div class="field-row">
            <input id="impCliPath" type="text" placeholder="Locate AssetStudio.CLI.exe" autocomplete="off">
            <button type="button" id="impBrowseCli" class="btn">Browse</button>
          </div>
        </div>
        <div class="field-grid">
          <div class="field">
            <label>Character ID (BAAD)</label>
            <input id="impCharId" type="text" placeholder="e.g. CH0321" autocomplete="off">
          </div>
          <div class="field">
            <label>BGM track (optional)</label>
            <input id="impBgmTrack" type="text" placeholder="e.g. 351 or Theme_351" autocomplete="off">
          </div>
        </div>
        <div class="field-grid">
          <div class="field">
            <label>Server</label>
            <select id="impServer">
              <option value="japan">Japan (JP)</option>
              <option value="global">Global</option>
              <option value="china">China (CN)</option>
            </select>
          </div>
          <div class="field">
            <label>Platform</label>
            <select id="impPlatform">
              <option value="windows">Windows</option>
              <option value="android">Android</option>
              <option value="ios">iOS</option>
            </select>
          </div>
        </div>
        <div class="field">
          <label>Local .bundle folder (optional, offline extraction)</label>
          <div class="field-row">
            <input id="impBundleDir" type="text" placeholder="Leave empty to download via BAAD" autocomplete="off">
            <button type="button" id="impBrowseBundle" class="btn">Browse</button>
          </div>
        </div>
      </div>

      <div id="impRawPane" style="display:none;flex-direction:column;gap:10px;">
        <div class="field">
          <label>Raw extracted character folder</label>
          <div class="field-row">
            <input id="impRawDir" type="text" placeholder="Select folder with .skel, .atlas, and .png" autocomplete="off">
            <button type="button" id="impBrowse" class="btn">Browse</button>
          </div>
        </div>
      </div>

      <div class="field-grid">
        <div class="field">
          <label>Target folder name (under myprojects)</label>
          <input id="impFolder" type="text" placeholder="e.g. ch0321" autocomplete="off">
        </div>
        <div class="field">
          <label>Title</label>
          <input id="impTitle" type="text" placeholder="e.g. CH0321" autocomplete="off">
        </div>
      </div>
      <div id="impProgressWrap" style="display:none;flex-direction:column;gap:5px;padding:8px 10px;border-radius:10px;background:var(--surface-soft, rgba(18,138,250,0.08));border:1px solid var(--border);">
        <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;font-size:12px;">
          <span id="impProgressLabel" style="font-weight:600;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">Preparing...</span>
          <span id="impProgressPct" style="font-weight:600;color:var(--accent, #128afa);white-space:nowrap;">0%</span>
        </div>
        <div style="height:6px;border-radius:999px;background:var(--border);overflow:hidden;">
          <div id="impProgressFill" style="height:100%;width:0%;background:var(--accent, #128afa);border-radius:999px;transition:width 0.25s ease;"></div>
        </div>
        <div id="impProgressStats" style="font-size:11px;color:var(--text-muted);">Imported: 0 · Skipped: 0 · Failed: 0</div>
      </div>
      <div class="imp-log" id="impLog"></div>
      <div class="modal-err" id="impErr"></div>
    </div>
    <div class="modal-foot">
      <button type="button" class="btn" data-close="importModal">Cancel</button>
      <button type="button" id="impStopBatch" class="btn" style="display:none;background:#dc2626;border-color:#dc2626;color:#ffffff;font-weight:600;">Stop</button>
      <button type="button" id="impSubmit" class="btn active-tool">Extract and import</button>
    </div>
  </div>
</div>

<!-- Batch Update Modal -->
<div class="modal-backdrop" id="updateModal">
  <div class="modal">
    <div class="modal-head">
      <h3>Update production engine</h3>
      <button type="button" class="modal-close" data-close="updateModal">&times;</button>
    </div>
    <div class="modal-body">
      <p class="confirm-text" id="updSummary"></p>
      <p class="confirm-sub">Only index.html, assets/, css/, and js/ are updated. Character assets, JSON configs, masks, and workshopid remain untouched.</p>
    </div>
    <div class="modal-foot">
      <button type="button" class="btn" data-close="updateModal">Cancel</button>
      <button type="button" id="updConfirm" class="btn active-tool">Update all</button>
    </div>
  </div>
</div>

<!-- Delete Modal -->
<div class="modal-backdrop" id="deleteModal">
  <div class="modal">
    <div class="modal-head">
      <h3>Delete lobby</h3>
      <button type="button" class="modal-close" data-close="deleteModal">&times;</button>
    </div>
    <div class="modal-body">
      <p class="confirm-text" id="delSummary"></p>
      <p class="confirm-sub" id="delPath"></p>
      <p class="confirm-sub" id="delTrashNote">The folder will be moved to the Windows Recycle Bin so you can restore it anytime.</p>
      <div class="modal-err" id="delErr"></div>
    </div>
    <div class="modal-foot">
      <button type="button" class="btn" data-close="deleteModal">Cancel</button>
      <button type="button" id="delConfirm" class="btn danger">Delete</button>
    </div>
  </div>
</div>

<div class="hitbox-overlay" id="hitboxOverlay">
  <div class="hb-box pat" id="hbPatBox"><span class="hb-tag">Pat</span></div>
  <div class="hb-box talk" id="hbTalkBox"><span class="hb-tag">Talk</span></div>
</div>

)HTML";

  html += R"HTML(<!-- Shittim Chest Settings View (mounted inside #workspacePanel) -->
<div class="settings-view" id="settingsView">
    <div class="modal-head">
      <h3>Shittim Chest Settings</h3>
      <button type="button" id="btnCloseSettingsView" class="btn sm" title="Back to Lobbies (Esc)">&larr; Back to Lobbies</button>
    </div>
    <div class="dt-tabs" role="tablist">
      <button type="button" class="dt-tab active" data-settings-tab="general">General</button>
      <button type="button" class="dt-tab" data-settings-tab="devtools">DevTools <span class="dt-badge" id="dtCharBadge" style="margin-left:5px;">Arona</span></button>
    </div>
    <div class="modal-body" id="settingsPaneGeneral" style="gap:14px;">
      <div class="prop-section" style="margin-top:0;">System &amp; Performance</div>
      <div class="field">
        <label for="setGpu">GPU rendering mode</label>
        <select id="setGpu" class="sel" style="width:100%;">
          <option value="igpu">iGPU (Power Saving)</option>
          <option value="dgpu">Discrete GPU (High Performance)</option>
        </select>
      </div>
      <div class="field">
        <label for="setLiveMode">Live classroom</label>
        <select id="setLiveMode" class="sel" style="width:100%;">
          <option value="always">Always active (no pause while open)</option>
          <option value="focus">Active when focused (pause in background)</option>
          <option value="off">Disabled (static classroom)</option>
        </select>
      </div>
      <div class="field">
        <label for="setClassroomFps">Shittim Chest (Arona / Plana) FPS</label>
        <select id="setClassroomFps" class="sel" style="width:100%;">
          <option value="30">30 FPS</option>
          <option value="60">60 FPS</option>
          <option value="0">Unlimited</option>
        </select>
      </div>
      <div class="field">
        <label for="setDevtoolsFps">DevTools FPS</label>
        <select id="setDevtoolsFps" class="sel" style="width:100%;">
          <option value="30">30 FPS</option>
          <option value="60">60 FPS</option>
          <option value="0">Unlimited</option>
        </select>
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Open Shittim Chest in fullscreen (F11 to toggle)</span>
        <label class="we-check"><input id="setStartFullscreen" type="checkbox" checked></label>
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Clean classroom mode (Hide UI, press H)</span>
        <label class="we-check"><input id="setCleanUiMode" type="checkbox"></label>
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Show Arona / Plana subtitles</span>
        <label class="we-check"><input id="setShowSubtitles" type="checkbox" checked></label>
      </div>
      <div class="prop-row-inline" id="setWallpaperSubModeRow">
        <span class="prop-label">Arona / Plana &amp; default subtitles</span>
        <select id="setWallpaperSubMode" class="sel" style="width:auto;min-width:195px;">
          <option value="bubble">Speech Bubble (Near Character)</option>
          <option value="memorial">Memorial Lobby Style (Bottom)</option>
        </select>
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Blue Archive Click FX (touch ripples &amp; drag trail)</span>
        <label class="we-check"><input id="setClickFx" type="checkbox" checked></label>
      </div>
      <div class="prop-row-inline" style="gap:10px;">
        <span class="prop-label" id="setStartupLabel">Run Shittim Chest on Windows startup</span>
        <div style="display:inline-flex;align-items:center;gap:8px;flex-shrink:0;">
          <button id="setHighPriorityBtn" class="btn" type="button" title="Use Windows Task Scheduler to bypass startup delay" style="display:inline-flex;align-items:center;gap:5px;white-space:nowrap;padding:4px 9px;font-size:11.5px;">
            <span id="setHighPriorityIcon" style="display:inline-flex;align-items:center;"></span>
            <span id="setHighPriorityBtnText">Set high priority</span>
          </button>
          <label class="we-check"><input id="setLaunchOnStartup" type="checkbox"></label>
        </div>
      </div>
      <div class="field" id="setStartupActionField">
        <label for="setStartupAction">On startup</label>
        <select id="setStartupAction" class="sel" style="width:100%;">
          <option value="wallpaper">Restore last wallpaper (tray)</option>
          <option value="shittim">Open Shittim Chest</option>
          <option value="both">Restore wallpaper &amp; open Shittim Chest</option>
        </select>
      </div>

      <div class="prop-section">Wallpaper Playback</div>
      <div class="field">
        <label for="setPbFocused">Other application focused</label>
        <select id="setPbFocused" class="sel" style="width:100%;">
          <option value="keep_running">Keep running</option>
          <option value="mute">Mute</option>
          <option value="pause">Pause</option>
        </select>
      </div>
      <div class="field">
        <label for="setPbMaximized">Other application maximized</label>
        <select id="setPbMaximized" class="sel" style="width:100%;">
          <option value="keep_running">Keep running</option>
          <option value="mute">Mute</option>
          <option value="pause">Pause</option>
          <option value="stop">Stop (free memory)</option>
        </select>
      </div>
      <div class="field">
        <label for="setPbFullscreen">Other application fullscreen</label>
        <select id="setPbFullscreen" class="sel" style="width:100%;">
          <option value="keep_running">Keep running</option>
          <option value="mute">Mute</option>
          <option value="pause">Pause</option>
          <option value="stop">Stop (free memory)</option>
        </select>
      </div>
      <div class="field">
        <label for="setPbPlayingAudio">Other application playing audio</label>
        <select id="setPbPlayingAudio" class="sel" style="width:100%;">
          <option value="keep_running">Keep running</option>
          <option value="mute">Mute</option>
          <option value="pause">Pause</option>
        </select>
      </div>
      <div class="field">
        <label for="setPbDisplayAsleep">Display asleep</label>
        <select id="setPbDisplayAsleep" class="sel" style="width:100%;">
          <option value="keep_running">Keep running</option>
          <option value="pause">Pause</option>
          <option value="stop">Stop (free memory)</option>
        </select>
      </div>
      <div class="field">
        <label for="setPbOnBattery">Laptop on battery</label>
        <select id="setPbOnBattery" class="sel" style="width:100%;">
          <option value="keep_running">Keep running</option>
          <option value="pause">Pause</option>
          <option value="stop">Stop (free memory)</option>
        </select>
      </div>

      <div class="prop-section">Library Folders</div>
      <div class="field">
        <label for="setProjectsDir">Lobbies / Projects folder</label>
        <div class="field-row">
          <input id="setProjectsDir" type="text" placeholder="Default: %LOCALAPPDATA%\Shittim-Chest-Studio\lobbies (or Wallpaper Engine myprojects)" autocomplete="off">
          <button type="button" id="setBrowseProjects" class="btn">Browse</button>
          <button type="button" id="setClearProjects" class="btn" title="Reset to default lobbies folder">Reset</button>
        </div>
      </div>
      <div class="field">
        <label for="setWorkshopDir">Workshop folder (optional)</label>
        <div class="field-row">
          <input id="setWorkshopDir" type="text" placeholder="e.g. C:\Program Files (x86)\Steam\steamapps\workshop\content\431960" autocomplete="off">
          <button type="button" id="setBrowseWorkshop" class="btn">Browse</button>
          <button type="button" id="setClearWorkshop" class="btn" title="Clear workshop folder">Clear</button>
        </div>
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Update production engine for all lobbies</span>
        <button type="button" id="btnUpdateAll" class="btn" style="height:28px;padding:0 12px;font-size:12px;">Update all</button>
      </div>

      <div class="prop-section">Updates <span id="setAppVersion" style="font-weight:500;opacity:0.75;margin-left:4px;">v0.1.1</span></div>
      <div class="prop-row-inline">
        <span class="prop-label">Automatically check for app updates on startup</span>
        <label class="we-check"><input id="setAutoCheckUpdates" type="checkbox" checked></label>
      </div>
      <div class="prop-row-inline" style="gap:8px;flex-wrap:wrap;">
        <span class="prop-label">App &amp; curated presets (GitHub)</span>
        <div style="display:inline-flex;align-items:center;gap:6px;flex-wrap:wrap;">
          <button type="button" id="setSyncPresets" class="btn" style="height:28px;padding:0 10px;font-size:12px;">Sync presets</button>
          <button type="button" id="setCheckAppUpdate" class="btn" style="height:28px;padding:0 10px;font-size:12px;">Check for updates</button>
          <button type="button" id="setInstallAppUpdate" class="btn active-tool" style="display:none;height:28px;padding:0 10px;font-size:12px;">Install &amp; restart</button>
        </div>
      </div>
      <div id="setUpdateStatus" style="font-size:11.5px;color:var(--text-muted);line-height:1.4;margin-top:-2px;"></div>
      <div id="setUpdateProgWrap" style="display:none;flex-direction:column;gap:4px;margin-top:2px;">
        <div style="width:100%;height:6px;border-radius:999px;background:rgba(128,128,128,0.22);overflow:hidden;">
          <div id="setUpdateProgFill" style="height:100%;width:0%;background:var(--accent, #128afa);border-radius:999px;transition:width 0.2s ease;"></div>
        </div>
      </div>

      <div class="prop-section">Shittim Chest Audio</div>
      <div class="field">
        <label for="setBgmTrack">Background music (BGM)</label>
        <select id="setBgmTrack" class="sel" style="width:100%;">
          <option value="aoharu">Aoharu (Original)</option>
          <option value="aoharu_concert">Aoharu (Sound Archive Concert)</option>
          <option value="aoharu_band">Aoharu (Band Arrange)</option>
          <option value="re_aoharu">RE Aoharu</option>
          <option value="aoharu_orchestra">Aoharu (Sound Archive Orchestra)</option>
        </select>
      </div>
      <div class="prop-row">
        <div class="prop-row-inline">
          <span class="prop-label">BGM volume</span>
          <span class="prop-val" id="setBgmVolVal">35%</span>
        </div>
        <input id="setBgmVol" class="prop-range" type="range" min="0" max="1" step="0.05">
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Mute BGM</span>
        <label class="we-check"><input id="setBgmMute" type="checkbox"></label>
      </div>
      <div class="prop-row">
        <div class="prop-row-inline">
          <span class="prop-label">Arona &amp; Plana voice volume</span>
          <span class="prop-val" id="setVoiceVolVal">85%</span>
        </div>
        <input id="setVoiceVol" class="prop-range" type="range" min="0" max="1" step="0.05">
      </div>
      <div class="prop-row-inline">
        <span class="prop-label">Mute Arona &amp; Plana</span>
        <label class="we-check"><input id="setVoiceMute" type="checkbox"></label>
      </div>
    </div>
    <div class="modal-foot" id="settingsFootGeneral">
      <button type="button" id="btnCancelSettings" class="btn">Cancel</button>
      <button type="button" id="setSave" class="btn active-tool">Save settings</button>
    </div>
)HTML";

  html += R"HTML(    <!-- Shittim DevTools Tab (Alt+D) -->
    <div id="settingsPaneDevtools" class="is-hidden" style="display:flex;flex-direction:column;min-height:0;flex:1;overflow:hidden;">
  <div class="dt-tabs" role="tablist">
    <button type="button" class="dt-tab active" data-dt-tab="stage">Stage &amp; framing</button>
    <button type="button" class="dt-tab" data-dt-tab="expr">Expressions</button>
    <button type="button" class="dt-tab" data-dt-tab="voice">Talks &amp; cues</button>
  </div>
  <div class="dt-body">
    <div class="dt-pane active" data-dt-pane="stage">
      <div class="dt-sec">Classroom stage</div>
      <div class="dt-row">
        <span class="prop-label">Idle pose</span>
        <select id="dtIdleSel" class="sel" style="height:28px;font-size:12.5px;"></select>
      </div>
      <div class="dt-grid2">
        <div class="dt-slider"><div class="dt-slider-head"><span>Zoom</span><span class="dt-val" id="dtStageZoomVal">1.00</span></div><input id="dtStageZoom" class="prop-range" type="range" min="0.75" max="1.60" step="0.02"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Time scale</span><span class="dt-val" id="dtTimeScaleVal">1.00</span></div><input id="dtTimeScale" class="prop-range" type="range" min="0.2" max="2.0" step="0.05"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Offset X</span><span class="dt-val" id="dtStageOffXVal">0</span></div><input id="dtStageOffX" class="prop-range" type="range" min="-400" max="400" step="5"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Offset Y</span><span class="dt-val" id="dtStageOffYVal">0</span></div><input id="dtStageOffY" class="prop-range" type="range" min="-300" max="300" step="5"></div>
      </div>
      <div class="dt-grid2">
        <div class="dt-slider"><div class="dt-slider-head"><span>Hologram ms</span><span class="dt-val" id="dtHoloDurVal">1000</span></div><input id="dtHoloDur" class="prop-range" type="range" min="400" max="2400" step="50"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Hologram glow</span><span class="dt-val" id="dtHoloGlowVal">1.00</span></div><input id="dtHoloGlow" class="prop-range" type="range" min="0" max="2.0" step="0.05"></div>
      </div>
      <div class="dt-row">
        <span class="prop-label">Hologram teleport</span>
        <button type="button" id="dtReplayHolo" class="btn sm">Replay transition</button>
      </div>
      <div class="dt-row">
        <span class="prop-label">Bubble side</span>
        <select id="dtStageBubSide" class="sel" style="height:28px;font-size:12.5px;">
          <option value="auto">Auto</option>
          <option value="left">Left (tail right)</option>
          <option value="right">Right (tail left)</option>
        </select>
      </div>
      <div class="dt-grid2">
        <div class="dt-slider"><div class="dt-slider-head"><span>Bubble X</span><span class="dt-val" id="dtStageBubXVal">0</span></div><input id="dtStageBubX" class="prop-range" type="range" min="-400" max="400" step="4"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Bubble Y</span><span class="dt-val" id="dtStageBubYVal">0</span></div><input id="dtStageBubY" class="prop-range" type="range" min="-300" max="300" step="4"></div>
      </div>

      <div class="dt-sec">Close-up (_spr) framing</div>
      <div class="dt-grid2">
        <div class="dt-slider"><div class="dt-slider-head"><span>Scale</span><span class="dt-val" id="dtSprScaleVal">1.00</span></div><input id="dtSprScale" class="prop-range" type="range" min="0.65" max="1.50" step="0.02"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Eye track</span><span class="dt-val" id="dtEyeStrVal">0.85</span></div><input id="dtEyeStr" class="prop-range" type="range" min="0" max="1.5" step="0.05"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Pat track</span><span class="dt-val" id="dtPatStrVal">0.85</span></div><input id="dtPatStr" class="prop-range" type="range" min="0" max="1.5" step="0.05"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Offset X</span><span class="dt-val" id="dtSprOffXVal">0</span></div><input id="dtSprOffX" class="prop-range" type="range" min="-300" max="300" step="5"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Offset Y</span><span class="dt-val" id="dtSprOffYVal">0</span></div><input id="dtSprOffY" class="prop-range" type="range" min="-300" max="300" step="5"></div>
      </div>
      <div class="dt-row">
        <span class="prop-label">Show speech bubble</span>
        <label class="we-check"><input id="dtShowBubble" type="checkbox"></label>
      </div>
      <div class="dt-grid2">
        <div class="dt-slider"><div class="dt-slider-head"><span>Bubble X</span><span class="dt-val" id="dtBubXVal">0</span></div><input id="dtBubX" class="prop-range" type="range" min="-240" max="240" step="4"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Bubble Y</span><span class="dt-val" id="dtBubYVal">0</span></div><input id="dtBubY" class="prop-range" type="range" min="-240" max="120" step="4"></div>
      </div>

      <div class="dt-sec">Hitboxes (Pat &amp; Talk)</div>
      <div class="dt-row">
        <span class="prop-label">Show hitboxes overlay</span>
        <label class="we-check"><input id="dtShowHb" type="checkbox"></label>
      </div>
      <div class="dt-grid2">
        <div class="dt-slider"><div class="dt-slider-head"><span>Pat X</span><span class="dt-val" id="dtPatXVal">0.24</span></div><input id="dtPatX" class="prop-range" type="range" min="0" max="0.9" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Pat Y</span><span class="dt-val" id="dtPatYVal">0.08</span></div><input id="dtPatY" class="prop-range" type="range" min="0" max="0.9" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Pat W</span><span class="dt-val" id="dtPatWVal">0.52</span></div><input id="dtPatW" class="prop-range" type="range" min="0.1" max="1" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Pat H</span><span class="dt-val" id="dtPatHVal">0.30</span></div><input id="dtPatH" class="prop-range" type="range" min="0.1" max="0.8" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Talk X</span><span class="dt-val" id="dtTalkXVal">0.18</span></div><input id="dtTalkX" class="prop-range" type="range" min="0" max="0.9" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Talk Y</span><span class="dt-val" id="dtTalkYVal">0.39</span></div><input id="dtTalkY" class="prop-range" type="range" min="0" max="0.9" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Talk W</span><span class="dt-val" id="dtTalkWVal">0.64</span></div><input id="dtTalkW" class="prop-range" type="range" min="0.1" max="1" step="0.01"></div>
        <div class="dt-slider"><div class="dt-slider-head"><span>Talk H</span><span class="dt-val" id="dtTalkHVal">0.44</span></div><input id="dtTalkH" class="prop-range" type="range" min="0.1" max="0.9" step="0.01"></div>
      </div>
    </div>

    <div class="dt-pane" data-dt-pane="expr">
      <div class="dt-row">
        <span class="dt-sec" style="margin:0;border:0;padding:0;">Expression overlay</span>
        <button type="button" id="dtClearExpr" class="btn sm">Clear expr</button>
      </div>
      <div class="dt-note" id="dtExprHint">Click character to enter close-up to preview expressions.</div>
      <div class="dt-expr-grid" id="dtExprGrid"></div>
      <div class="dt-sec">Quick animation test</div>
      <div class="dt-anim-grid" id="dtAnimGrid">
        <button type="button" class="btn sm" data-dt-anim="Idle_01">Idle_01</button>
        <button type="button" class="btn sm" data-dt-anim="Look_01">Look_01</button>
        <button type="button" class="btn sm" data-dt-anim="LookEnd_01">LookEnd_01</button>
        <button type="button" class="btn sm" data-dt-anim="Pat_01">Pat_01</button>
        <button type="button" class="btn sm" data-dt-anim="PatEnd_01">PatEnd_01</button>
        <button type="button" class="btn sm" data-dt-anim="Eye_Close_01">Eye_Close_01</button>
      </div>
    </div>

    <div class="dt-pane" data-dt-pane="voice">
      <div class="dt-row" style="margin-top:2px;">
        <span class="dt-sec" style="margin:0;border:0;padding:0;">Work-in greetings (_work_in)</span>
        <button type="button" id="dtAddWorkIn" class="btn sm">+ Add</button>
      </div>
      <div class="dt-talk-list" id="dtWorkInList"></div>
      <div class="dt-row" style="margin-top:8px;">
        <span class="dt-sec" style="margin:0;border:0;padding:0;">Talk reactions (_work_talk)</span>
        <button type="button" id="dtAddTalk" class="btn sm">+ Add</button>
      </div>
      <div class="dt-talk-list" id="dtTalkList"></div>
      <div class="dt-row" style="margin-top:10px;">
        <span class="dt-sec" style="margin:0;border:0;padding:0;">Classroom talks (bubble per voice)</span>
      </div>
      <div class="dt-talk-list" id="dtClassroomTalkList"></div>
    </div>
  </div>
  <div class="dt-foot">
    <button type="button" id="dtBackClassroom" class="btn sm active-tool">Back to classroom</button>
    <button type="button" id="dtSaveConfig" class="btn sm">Save config</button>
    <button type="button" id="dtReset" class="btn sm danger">Reset</button>
  </div>
    </div>
</div>

<div class="toast-stack" id="toastStack"></div>
)HTML";

  html += R"HTML(<script>
(() => {
  const SHITTIM_BASE = "https://ba-studio.local/__ui/shittim/";
  const SPINE_JS_URL = "https://ba-studio.local/__ui/js/spine-webgl-4.2.js";
  const DENS_MAP = { sm: "118px", md: "146px", lg: "184px" };
  const REDUCED_MOTION = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  const NO_IMG_SVG = `<svg viewBox="0 0 64 64" fill="none" xmlns="http://www.w3.org/2000/svg">
    <rect x="10" y="14" width="44" height="36" rx="5" stroke="currentColor" stroke-width="3.5"/>
    <path d="M16 42L27 31L35 39L42 32L49 42H16Z" fill="currentColor" opacity="0.72"/>
    <circle cx="24" cy="24" r="3.5" fill="currentColor"/>
  </svg>`;

  const SPEECH_LINES = {
    arona: [
      "It's time for work, Sensei.",
      "Um... which Memorial Lobby should we open today?",
      "Everything on the desk is ready whenever you are.",
      "Need to tune bokeh or subtitles? Double-click any lobby to open Studio."
    ],
    plana: [
      "All systems nominal, Sensei.",
      "Quiet hours inside the Shittim Chest.",
      "Awaiting your next lobby selection.",
      "Double-click any entry when you are ready to launch Studio."
    ]
  };

  const state = {
    chars: [],
    selectedIndex: -1,
    props: [],
    wallpaper: { running: false, paused: false, muted: false, fps: 30, charDir: "", title: "" },
    gpuPreference: "igpu",
    weMyProjectsDir: "",
    weWorkshopDir: "",
    defaultProjectsDir: "",
    theme: localStorage.getItem("shittim_theme") === "plana" ? "plana" : "arona",
    bgmEnabled: localStorage.getItem("shittim_bgm_enabled") !== "off",
    bgmTrack: (() => {
      const saved = localStorage.getItem("shittim_bgm_track");
      return ["aoharu", "aoharu_concert", "aoharu_band", "re_aoharu", "aoharu_orchestra"].includes(saved) ? saved : "aoharu";
    })(),
    bgmVolume: (() => {
      const raw = localStorage.getItem("shittim_bgm_vol");
      const v = raw === null ? 0.35 : Number(raw);
      return Number.isFinite(v) && v >= 0 && v <= 1 ? v : 0.35;
    })(),
    liveEnabled: false,
    liveInitialized: false,
    drawerOpen: false,
    search: "",
    sort: "title-asc",
    filter: "all",
    density: localStorage.getItem("ba_grid_dens") || "md",
    thumbRev: 1,
    exportIdx: -1,
    ctxIdx: -1,
    deleteIdx: -1,
    speechIdx: 0,
    panelCollapsed: false,
    panelWidthPx: Number(localStorage.getItem("shittim_panel_width")) || 0,
  };

  const UI_PREF_KEYS = [
    "shittim_theme",
    "shittim_bgm_enabled",
    "shittim_bgm_track",
    "shittim_bgm_vol",
    "ba_grid_dens",
    "shittim_panel_width",
    "shittim_live_classroom",
    "shittim_clean_ui",
    "shittim_show_subtitles",
    "shittim_subtitle_style",
    "shittim_wallpaper_sub_mode",
    "shittim_click_fx",
  ];
  const UI_PREF_KEY_SET = new Set(UI_PREF_KEYS);
  let isHydratingUiPrefs = false;
  let uiPrefsMigrated = false;
  let uiPrefsPending = {};
  let uiPrefsTimer = 0;

  function collectLocalUiPrefs() {
    const out = {};
    for (const k of UI_PREF_KEYS) {
      try {
        const v = localStorage.getItem(k);
        if (v !== null && typeof v === "string" && v.length <= 128) out[k] = v;
      } catch (_) {}
    }
    return out;
  }

  function flushUiPrefs() {
    if (uiPrefsTimer) { clearTimeout(uiPrefsTimer); uiPrefsTimer = 0; }
    const keys = Object.keys(uiPrefsPending);
    if (!keys.length) return;
    const prefs = uiPrefsPending;
    uiPrefsPending = {};
    try { post({ type: "saveUiPrefs", prefs }); } catch (_) {}
  }

  function persistUiPref(key, value, opts = {}) {
    if (!UI_PREF_KEY_SET.has(key)) return;
    const strVal = String(value);
    try { localStorage.setItem(key, strVal); } catch (_) {}
    if (isHydratingUiPrefs) return;
    uiPrefsPending[key] = strVal;
    const debounceMs = Number(opts && opts.debounceMs) || 0;
    if (debounceMs > 0) {
      if (uiPrefsTimer) clearTimeout(uiPrefsTimer);
      uiPrefsTimer = setTimeout(flushUiPrefs, debounceMs);
    } else {
      flushUiPrefs();
    }
  }

  const SHITTIM_BGM_TRACKS = {
    aoharu: { label: "Aoharu (Original)", file: "bgm/Track_34_Nor_Aoharu.ogg" },
    aoharu_concert: { label: "Aoharu (Sound Archive Concert)", file: "bgm/Sound_Archive_Concert_Aoharu.ogg" },
    aoharu_band: { label: "Aoharu (Band Arrange)", file: "bgm/Track_152_Mitsukiyo_Aoharu_Band_Arrange.ogg" },
    re_aoharu: { label: "RE Aoharu", file: "bgm/Track_59_Nor_RE_Aoharu.ogg" },
    aoharu_orchestra: { label: "Aoharu (Sound Archive Orchestra)", file: "bgm/Sound_Archive_Orchestra_Aoharu.ogg" },
  };

  const SHITTIM_THEMES = {
    arona: {
      workpage: "arona_workpage_daytime_2",
      closeup: "arona_spr",
      idles: ["Idle_00", "Idle_01", "Idle_02", "Idle_03"],
      expressions: Array.from({ length: 33 }, (_, i) => String(i).padStart(2, "0")).concat(["99"]),
      sitExitVoice: "arona_work_sit_exit_1.ogg",
      reactLine: "Eh?",
      holoColor: [0.18, 0.84, 1.0],
      lipMouths: ["Mouse_01", "Mouse_04"],
      workInVoices: [
        { voice: "arona_work_in_1.ogg", text: "Sensei! I've been waiting for you!", lipSync: true, cues: [{ atMs: 0, expression: "00" }, { atMs: 1100, expression: "01" }] },
        { voice: "arona_work_in_2.ogg", text: "Let's get to work!", lipSync: true, cues: [{ atMs: 0, expression: "01" }, { atMs: 1200, expression: "02" }] },
        { voice: "arona_work_in_3.ogg", text: "Any task you want to do in particular, Sensei?", lipSync: true, cues: [{ atMs: 0, expression: "02" }, { atMs: 1000, expression: "01" }] },
        { voice: "arona_work_in_4.ogg", text: "I can give you a hand with whatever you want!", lipSync: true, cues: [{ atMs: 0, expression: "01" }, { atMs: 1100, expression: "03" }] },
      ],
      idleVoices: {
        Idle_00: {
          inPool: ["arona_work_sleep_in_1.ogg", "arona_work_sleep_in_2.ogg"],
          inDelays: {
            "arona_work_sleep_in_1.ogg": 2000,
            "arona_work_sleep_in_2.ogg": 4000,
          },
          talkPool: [
            "arona_work_sleep_talk_1.ogg", "arona_work_sleep_talk_2.ogg", "arona_work_sleep_talk_3.ogg",
            "arona_work_sleep_talk_4.ogg", "arona_work_sleep_talk_5.ogg", "arona_work_sleep_talk_6.ogg",
          ],
          talkDelayMs: 4000,
          loopMin: 2,
          loopMax: 3,
          companions: [
            {
              anim: "Idle_12",
              chance: 0.30,
              holoColor: [1.0, 0.28, 0.85],
              followUpPool: ["np0035_work_aronasleeppeek_in_1_2.ogg", "np0035_work_aronasleeppeek_in_2_2.ogg"],
              followUpGapMs: 350,
            },
            {
              anim: "Idle_11",
              chance: 0.30,
              holoColor: [1.0, 0.28, 0.85],
              followUpPool: ["np0035_work_aronasleepsit_in_1_2.ogg", "np0035_work_aronasleepsit_in_2_2.ogg"],
              followUpGapMs: 350,
            },
          ],
          exitPool: ["arona_work_sleep_exit_1.ogg", "arona_work_sleep_exit_2.ogg", "arona_work_sleep_exit_3.ogg"],
        },
        Idle_01: {
          inPool: ["arona_work_watch_in_1.ogg", "arona_work_watch_in_2.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: ["arona_work_watch_talk_1.ogg", "arona_work_watch_talk_3.ogg"],
          talkDelayMs: 1000,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["arona_work_watch_exit_1.ogg", "arona_work_watch_exit_2.ogg"],
        },
        Idle_02: {
          inPool: ["arona_work_sit_in_1.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: ["arona_work_sit_talk_1.ogg", "arona_work_sit_talk_2.ogg", "arona_work_sit_talk_3.ogg"],
          talkDelayMs: 1000,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["arona_work_sit_exit_1.ogg", "arona_work_sit_exit_2.ogg", "arona_work_sit_exit_3.ogg"],
        },
        Idle_03: {
          inPool: ["arona_work_watering_in_1.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: ["arona_work_watering_talk_1.ogg", "arona_work_watering_talk_2.ogg"],
          talkDelayMs: 1000,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["arona_work_watering_exit_1.ogg"],
        },
      },
      voices: [
        "arona_work_in_1.ogg", "arona_work_in_2.ogg", "arona_work_in_3.ogg", "arona_work_in_4.ogg",
        "arona_work_sleep_in_1.ogg", "arona_work_sleep_in_2.ogg",
        "arona_work_sleep_talk_1.ogg", "arona_work_sleep_talk_2.ogg", "arona_work_sleep_talk_3.ogg",
        "arona_work_sleep_talk_4.ogg", "arona_work_sleep_talk_5.ogg", "arona_work_sleep_talk_6.ogg",
        "arona_work_sleep_exit_1.ogg", "arona_work_sleep_exit_2.ogg", "arona_work_sleep_exit_3.ogg",
        "arona_work_watch_in_1.ogg", "arona_work_watch_in_2.ogg",
        "arona_work_watch_talk_1.ogg", "arona_work_watch_talk_3.ogg",
        "arona_work_watch_exit_1.ogg", "arona_work_watch_exit_2.ogg",
        "arona_work_watering_in_1.ogg", "arona_work_watering_talk_1.ogg", "arona_work_watering_talk_2.ogg", "arona_work_watering_exit_1.ogg",
        "arona_work_sit_in_1.ogg", "arona_work_sit_exit_1.ogg", "arona_work_sit_exit_2.ogg", "arona_work_sit_exit_3.ogg",
        "arona_work_sit_talk_1.ogg", "arona_work_sit_talk_2.ogg", "arona_work_sit_talk_3.ogg",
        "arona_work_talk_1.ogg", "arona_work_talk_2.ogg", "arona_work_talk_3.ogg", "arona_work_talk_4.ogg",
        "arona_work_talk_5.ogg", "arona_work_talk_6.ogg", "arona_work_talk_7_1.ogg", "arona_work_talk_7_2.ogg",
      ],
    },
    plana: {
      workpage: "arona_workpage_nighttime_2",
      closeup: "NP0035_spr",
      idles: ["Idle_00", "Idle_01", "Idle_02", "Idle_03", "Idle_04"],
      expressions: Array.from({ length: 21 }, (_, i) => String(i).padStart(2, "0")).concat(["99"]),
      sitExitVoice: "np0035_work_sit_exit_1.ogg",
      reactLine: "Oh!",
      holoColor: [1.0, 0.28, 0.85],
      lipMouths: ["Mouth_10", "Mouth_12"],
      workInVoices: [
        {
          sequence: [
            { voice: "np0035_work_in_1_1.ogg", text: "Connection confirmed.", lipSync: true, cues: [{ atMs: 0, expression: "00" }] },
            { voice: "np0035_work_in_1_2.ogg", text: "Sensei. I've been waiting for you.", lipSync: true, cues: [{ atMs: 0, expression: "01" }, { atMs: 1000, expression: "02" }] },
          ],
        },
        { voice: "np0035_work_in_2.ogg", text: "It's time for work, Sensei.", lipSync: true, cues: [{ atMs: 0, expression: "00" }, { atMs: 1200, expression: "01" }] },
        { voice: "np0035_work_in_3.ogg", text: "Any task you'd like to start in particular, Sensei?", lipSync: true, cues: [{ atMs: 0, expression: "01" }, { atMs: 1100, expression: "00" }] },
        { voice: "np0035_work_in_4.ogg", text: "I'm on standby... There are many tasks that need to be addressed.", lipSync: true, cues: [{ atMs: 0, expression: "02" }, { atMs: 1200, expression: "01" }] },
      ],
      idleVoices: {
        Idle_00: {
          inPool: ["np0035_work_cabinet_in_1.ogg", "np0035_work_cabinet_in_2.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: ["np0035_work_cabinet_talk_1.ogg", "np0035_work_cabinet_talk_2.ogg"],
          talkDelayMs: 1000,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["np0035_work_cabinet_exit_1.ogg"],
        },
        Idle_01: {
          inPool: ["np0035_work_sit_in_1.ogg", "np0035_work_sit_in_2.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: ["np0035_work_sit_in_1.ogg", "np0035_work_sit_in_2.ogg"],
          talkDelayMs: 1000,
          seqGapMs: 350,
          loopMin: 2,
          loopMax: 3,
          companions: [
            {
              anim: "Idle_11",
              chance: 0.50,
              holoColor: [0.18, 0.84, 1.0],
              inPool: [
                [
                  "arona_work_planasitpeek_in_1_1.ogg",
                  "np0035_work_planasitpeek_in_1_2.ogg",
                ],
              ],
              talkPool: [
                "np0035_work_planasitpeek_talk_1.ogg",
                "np0035_work_planasitpeek_talk_2.ogg",
              ],
              exitPool: ["np0035_work_planasitpeek_exit_1.ogg"],
            },
          ],
          exitPool: ["np0035_work_sit_exit_1.ogg"],
        },
        Idle_02: {
          inPool: ["np0035_work_umbrella_in_1.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: ["np0035_work_umbrella_talk_1.ogg", "np0035_work_umbrella_talk_2.ogg"],
          talkDelayMs: 1000,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["np0035_work_umbrella_exit_1.ogg"],
        },
        Idle_03: {
          inPool: [
            [
              "arona_work_planawatchsky_in_1_1.ogg",
              "np0035_work_planawatchsky_in_1_2.ogg",
              "arona_work_planawatchsky_in_1_3.ogg",
            ],
          ],
          inDelayMs: [1000, 2000],
          talkPool: [
            [
              "arona_work_planawatchsky_talk_1_1.ogg",
              "np0035_work_planawatchsky_talk_1_2.ogg",
            ],
          ],
          talkDelayMs: 1000,
          seqGapMs: 350,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["np0035_work_planawatchsky_exit_1.ogg"],
        },
        Idle_04: {
          inPool: ["arona_work_watchpot_in_1.ogg"],
          inDelayMs: [1000, 2000],
          talkPool: [
            [
              "arona_work_watchpot_talk_1.ogg",
              "np0035_work_watchpot_talk_1.ogg",
            ],
          ],
          talkDelayMs: 1000,
          seqGapMs: 350,
          loopMin: 2,
          loopMax: 3,
          exitPool: ["np0035_work_watchpot_exit_1.ogg"],
        },
      },
      voices: [
        "np0035_work_in_1_1.ogg", "np0035_work_in_1_2.ogg", "np0035_work_in_2.ogg", "np0035_work_in_3.ogg", "np0035_work_in_4.ogg",
        "np0035_work_cabinet_in_1.ogg", "np0035_work_cabinet_in_2.ogg", "np0035_work_cabinet_talk_1.ogg", "np0035_work_cabinet_talk_2.ogg", "np0035_work_cabinet_exit_1.ogg",
        "np0035_work_umbrella_in_1.ogg", "np0035_work_umbrella_talk_1.ogg", "np0035_work_umbrella_talk_2.ogg", "np0035_work_umbrella_exit_1.ogg",
        "np0035_work_planawatchsky_in_1_2.ogg", "np0035_work_planawatchsky_talk_1_2.ogg", "np0035_work_planawatchsky_exit_1.ogg",
        "np0035_work_watchpot_talk_1.ogg", "np0035_work_watchpot_exit_1.ogg",
        "np0035_work_planasitpeek_in_1_2.ogg", "np0035_work_planasitpeek_talk_1.ogg", "np0035_work_planasitpeek_talk_2.ogg", "np0035_work_planasitpeek_exit_1.ogg",
        "np0035_work_sit_in_1.ogg", "np0035_work_sit_in_2.ogg", "np0035_work_sit_exit_1.ogg", "np0035_work_sit_talk_1.ogg",
        "np0035_work_talk_1.ogg", "np0035_work_talk_2.ogg", "np0035_work_talk_3.ogg", "np0035_work_talk_4.ogg", "np0035_work_talk_5.ogg",
      ],
    },
  };
)HTML";

  html += R"HTML(
  const CLASSROOM_VOICE_SUBTITLES = {
    // Arona Daytime — Idle_00 (Sleep, solo & duo with Plana Idle_12/Idle_11)
    "arona_work_sleep_in_1.ogg": "Zzz. Strawberry milk... Heeheehee.",
    "arona_work_sleep_in_2.ogg": "Eat all that? No, I couldn't...",
    "arona_work_sleep_talk_1.ogg": "Sensei, you're so...",
    "arona_work_sleep_talk_2.ogg": "...Heeheehee.",
    "arona_work_sleep_talk_3.ogg": "Zzz.",
    "arona_work_sleep_talk_4.ogg": "Me? Doze off? Never... Zzz.",
    "arona_work_sleep_talk_5.ogg": "Heehee. Yummy...",
    "arona_work_sleep_talk_6.ogg": "No, Sensei... You can't do that...",
    "arona_work_sleep_exit_1.ogg": "Wh-What? Huh?!",
    "arona_work_sleep_exit_2.ogg": "Ah?!",
    "arona_work_sleep_exit_3.ogg": "...Huh?",
    "np0035_work_aronasleeppeek_in_1_2.ogg": "Are you sleeping...?",
    "np0035_work_aronasleeppeek_in_2_2.ogg": "You're sleeping...",
    "np0035_work_aronasleepsit_in_1_2.ogg": "Strawberry milk...?",
    "np0035_work_aronasleepsit_in_2_2.ogg": "It's time to get going...",
    // Arona Daytime — Idle_01 (Watch)
    "arona_work_watch_in_1.ogg": "Another day means another clear sky.",
    "arona_work_watch_in_2.ogg": "Hmm... Maybe it'll rain.",
    "arona_work_watch_talk_1.ogg": "I wonder what's out there...",
    "arona_work_watch_talk_3.ogg": "...Hmm.",
    "arona_work_watch_exit_1.ogg": "Ah!",
    "arona_work_watch_exit_2.ogg": "Huh?",
    // Arona Daytime — Idle_02 (Sit)
    "arona_work_sit_in_1.ogg": "Mm-hmm... \u266c",
    "arona_work_sit_talk_1.ogg": "Lalala! \u266a",
    "arona_work_sit_talk_2.ogg": "Hmm hmm hmm... \u2669",
    "arona_work_sit_talk_3.ogg": "Oh, I wonder what today will bring! \u266c",
    "arona_work_sit_exit_1.ogg": "Eh?",
    "arona_work_sit_exit_2.ogg": "Huh?",
    "arona_work_sit_exit_3.ogg": "Ah!",
    // Arona Daytime — Idle_03 (Watering)
    "arona_work_watering_in_1.ogg": "Grow nice and big, okay?",
    "arona_work_watering_talk_1.ogg": "Here's some water for you.",
    "arona_work_watering_talk_2.ogg": "I wonder what kind of flower will bloom?",
    "arona_work_watering_exit_1.ogg": "Huh?",
    // Plana Nighttime — Idle_00 (Cabinet)
    "np0035_work_cabinet_in_1.ogg": "This place is...",
    "np0035_work_cabinet_in_2.ogg": "...I see.",
    "np0035_work_cabinet_talk_1.ogg": "Hmm, indeed.",
    "np0035_work_cabinet_talk_2.ogg": "Hmm... That's how it works.",
    "np0035_work_cabinet_exit_1.ogg": "Oh.",
    // Plana Nighttime — Idle_01 (Sit, solo & duo with Arona Idle_11)
    "np0035_work_sit_in_1.ogg": "Um...",
    "np0035_work_sit_in_2.ogg": "Um...",
    "np0035_work_sit_exit_1.ogg": "Oh!",
    "arona_work_planasitpeek_in_1_1.ogg": "*staaare*",
    "np0035_work_planasitpeek_in_1_2.ogg": "Um...",
    "np0035_work_planasitpeek_talk_1.ogg": "We're being watched.",
    "np0035_work_planasitpeek_talk_2.ogg": "This is tricky.",
    "np0035_work_planasitpeek_exit_1.ogg": "Ah.",
    // Plana Nighttime — Idle_02 (Umbrella)
    "np0035_work_umbrella_in_1.ogg": "When it rains...",
    "np0035_work_umbrella_talk_1.ogg": "This could be helpful.",
    "np0035_work_umbrella_talk_2.ogg": "I'll also...",
    "np0035_work_umbrella_exit_1.ogg": "Ah.",
    // Plana Nighttime — Idle_03 (WatchSky, duo)
    "arona_work_planawatchsky_in_1_1.ogg": "Do you see that, Plana?",
    "np0035_work_planawatchsky_in_1_2.ogg": "You mean that?",
    "arona_work_planawatchsky_in_1_3.ogg": "Yes! That!",
    "arona_work_planawatchsky_talk_1_1.ogg": "What about that over there?",
    "np0035_work_planawatchsky_talk_1_2.ogg": "Um...",
    "np0035_work_planawatchsky_exit_1.ogg": "...Oh.",
    // Plana Nighttime — Idle_04 (WatchPot, duo)
    "arona_work_watchpot_in_1.ogg": "Hmm...",
    "arona_work_watchpot_talk_1.ogg": "I wonder when it'll sprout...",
    "np0035_work_watchpot_talk_1.ogg": "Let's keep watching over it a little longer.",
    "np0035_work_watchpot_exit_1.ogg": "Ah.",
  };
)HTML";

  html += R"HTML(
  const DEVTOOLS_KEY = "shittim_devtools_v1";
  function makeDefaultDevConfig(theme) {
    const isPlana = theme === "plana";
    return {
      stage: { idle: "random", zoom: 1.0, offsetX: 0, offsetY: 0, timeScale: 1.0, targetFps: 30, holoDurationMs: 1000, holoGlow: 1.0, bubbleSide: "auto", bubbleX: 0, bubbleY: 0 },
      closeup: { scale: 1.0, offsetX: 0, offsetY: 0, eyeStrength: 0.85, patStrength: 0.85, bubbleX: isPlana ? 40 : 0, bubbleY: 0, showBubble: true },
      hitboxes: {
        show: false,
        pat: { x: 0.24, y: 0.08, w: 0.52, h: 0.30 },
        talk: { x: 0.18, y: 0.39, w: 0.64, h: 0.44 },
      },
      voice: { volume: 0.85, muted: false },
      workIns: isPlana ? [
        { voice: "np0035_work_in_1_1.ogg", expression: "00", text: "Connection confirmed.", group: "1" },
        { voice: "np0035_work_in_1_2.ogg", expression: "01", text: "Sensei. I've been waiting for you.", group: "1" },
        { voice: "np0035_work_in_2.ogg", expression: "00", text: "It's time for work, Sensei." },
        { voice: "np0035_work_in_3.ogg", expression: "01", text: "Any task you'd like to start in particular, Sensei?" },
        { voice: "np0035_work_in_4.ogg", expression: "02", text: "I'm on standby... There are many tasks that need to be addressed." },
      ] : [
        { voice: "arona_work_in_1.ogg", expression: "01", text: "Welcome back, Sensei! I've been waiting for you!" },
        { voice: "arona_work_in_2.ogg", expression: "01", text: "It's time for work, Sensei!" },
        { voice: "arona_work_in_3.ogg", expression: "02", text: "Any task you want to do in particular, Sensei?" },
        { voice: "arona_work_in_4.ogg", expression: "03", text: "I can give you a hand with whatever you want!" },
      ],
      talks: isPlana ? [
        { voice: "np0035_work_talk_1.ogg", expression: "01", text: "You can manage the tasks you need to complete from here." },
        { voice: "np0035_work_talk_2.ogg", expression: "02", text: "Sensei. Please choose a task." },
        { voice: "np0035_work_talk_3.ogg", expression: "16", text: "These are the tasks to be completed. Good luck." },
        { voice: "np0035_work_talk_4.ogg", expression: "07", text: "I'm confused. I don't understand this behavior... Please don't poke me or I'll break down." },
        { voice: "np0035_work_talk_5.ogg", expression: "04", text: "Understood. You don't have much to do right now. You're bored." },
      ] : [
        { voice: "arona_work_talk_1.ogg", expression: "01", text: "Manage tasks you need to complete from here!" },
        { voice: "arona_work_talk_2.ogg", expression: "02", text: "Sensei! Pick a task. I'll back you up!" },
        { voice: "arona_work_talk_3.ogg", expression: "05", text: "Here's everything on your docket. Adults have it rough, huh?" },
        { voice: "arona_work_talk_4.ogg", expression: "03", text: "There's lots of work to do, but I know you can do it!" },
        { voice: "arona_work_talk_5.ogg", expression: "10", text: "Take care of your health too. It's gotta take priority!" },
        { voice: "arona_work_talk_6.ogg", expression: "14", text: "Oh... That's a lot of work." },
        { voice: "arona_work_talk_7_1.ogg", voiceNext: "arona_work_talk_7_2.ogg", expression: "01", text: "You got this, Sensei!" },
      ],
      classroomBubbles: makeDefaultClassroomBubbles(isPlana),
    };
  }

  function makeDefaultClassroomBubbles(isPlana) {
    const out = {};
    const setAll = (files, side, x, y) => files.forEach((f) => { out[f] = { side, x, y }; });
    if (isPlana) {
      setAll(["np0035_work_cabinet_in_1.ogg", "np0035_work_cabinet_in_2.ogg", "np0035_work_cabinet_talk_1.ogg", "np0035_work_cabinet_talk_2.ogg", "np0035_work_cabinet_exit_1.ogg"], "auto", 16, -16);
      setAll(["np0035_work_sit_in_1.ogg", "np0035_work_sit_in_2.ogg", "np0035_work_sit_exit_1.ogg", "np0035_work_planasitpeek_in_1_2.ogg", "np0035_work_planasitpeek_talk_1.ogg", "np0035_work_planasitpeek_talk_2.ogg", "np0035_work_planasitpeek_exit_1.ogg"], "auto", -64, -16);
      setAll(["arona_work_planasitpeek_in_1_1.ogg"], "right", 232, -140);
      setAll(["arona_work_planawatchsky_in_1_1.ogg", "arona_work_planawatchsky_in_1_3.ogg", "arona_work_planawatchsky_talk_1_1.ogg"], "right", 40, -24);
      setAll(["np0035_work_planawatchsky_in_1_2.ogg", "np0035_work_planawatchsky_talk_1_2.ogg"], "left", -60, -44);
      setAll(["np0035_work_planawatchsky_exit_1.ogg"], "auto", -60, -44);
    } else {
      setAll(["arona_work_sleep_in_1.ogg", "arona_work_sleep_in_2.ogg", "arona_work_sleep_talk_1.ogg", "arona_work_sleep_talk_2.ogg", "arona_work_sleep_talk_3.ogg", "arona_work_sleep_talk_4.ogg", "arona_work_sleep_talk_5.ogg", "arona_work_sleep_talk_6.ogg", "arona_work_sleep_exit_1.ogg", "arona_work_sleep_exit_2.ogg", "arona_work_sleep_exit_3.ogg"], "auto", 244, -132);
      setAll(["np0035_work_aronasleeppeek_in_1_2.ogg", "np0035_work_aronasleeppeek_in_2_2.ogg"], "auto", 392, -380);
      setAll(["np0035_work_aronasleepsit_in_1_2.ogg", "np0035_work_aronasleepsit_in_2_2.ogg"], "auto", 475, -268);
      setAll(["arona_work_watch_in_1.ogg", "arona_work_watch_in_2.ogg", "arona_work_watch_talk_1.ogg", "arona_work_watch_talk_3.ogg", "arona_work_watch_exit_1.ogg", "arona_work_watch_exit_2.ogg"], "auto", 36, -44);
      setAll(["arona_work_sit_in_1.ogg", "arona_work_sit_talk_1.ogg", "arona_work_sit_talk_2.ogg", "arona_work_sit_talk_3.ogg", "arona_work_sit_exit_1.ogg", "arona_work_sit_exit_2.ogg", "arona_work_sit_exit_3.ogg"], "auto", 12, -136);
      setAll(["arona_work_watering_in_1.ogg", "arona_work_watering_talk_1.ogg", "arona_work_watering_talk_2.ogg", "arona_work_watering_exit_1.ogg"], "right", 44, -144);
    }
    return out;
  }

  function mergeDevConfig(theme, raw) {
    const d = makeDefaultDevConfig(theme);
    if (!raw || typeof raw !== "object") return d;
    const isLegacyTalks = Array.isArray(raw.talks) && raw.talks.some((t) => t && (
      t.voice === "np0035_work_sit_talk_1.ogg" || t.voice === "arona_work_sit_talk_1.ogg"
      || t.text === "All systems nominal, Sensei." || t.text === "It's time for work, Sensei!"
    ));
    const cleanBubbles = Object.assign({}, d.classroomBubbles);
    if (raw.classroomBubbles && typeof raw.classroomBubbles === "object") {
      for (const [k, v] of Object.entries(raw.classroomBubbles)) {
        if (!k || !v || typeof v !== "object") continue;
        const side = (v.side === "left" || v.side === "right") ? v.side : "auto";
        const x = Number(v.x) || 0;
        const y = Number(v.y) || 0;
        cleanBubbles[k] = { side, x, y };
      }
    }
    const out = {
      stage: Object.assign({}, d.stage, raw.stage || {}),
      closeup: Object.assign({}, d.closeup, raw.closeup || {}),
      hitboxes: {
        show: Boolean(raw.hitboxes && raw.hitboxes.show),
        pat: Object.assign({}, d.hitboxes.pat, raw.hitboxes && raw.hitboxes.pat || {}),
        talk: Object.assign({}, d.hitboxes.talk, raw.hitboxes && raw.hitboxes.talk || {}),
      },
      voice: Object.assign({}, d.voice, raw.voice || {}),
      workIns: Array.isArray(raw.workIns) && raw.workIns.length ? raw.workIns
        .filter((w) => !(w && (w.voice === "arona_work_in_3_1.ogg" || w.voice === "arona_work_in_3_2.ogg")))
        .map((w) => ({
          voice: String(w && w.voice || ""),
          voiceNext: w && w.voiceNext ? String(w.voiceNext) : "",
          expression: String(w && w.expression || ""),
          text: String(w && w.text || ""),
          group: w && w.group ? String(w.group) : "",
        })) : d.workIns,
      talks: Array.isArray(raw.talks) && raw.talks.length && !isLegacyTalks ? raw.talks.map((t) => ({
        voice: String(t && t.voice || ""),
        voiceNext: t && t.voiceNext ? String(t.voiceNext) : "",
        expression: String(t && t.expression || ""),
        text: String(t && t.text || ""),
      })) : d.talks,
      classroomBubbles: cleanBubbles,
    };
    out.stage.targetFps = Math.max(15, Math.min(60, Math.round(Number(out.stage.targetFps) || 30)));
    out.stage.timeScale = Math.max(0.2, Math.min(2.0, Number(out.stage.timeScale) || 1.0));
    out.stage.holoDurationMs = Math.max(400, Math.min(2400, Math.round(Number(out.stage.holoDurationMs) || 1000)));
    out.stage.holoGlow = Math.max(0, Math.min(2.0, Number(out.stage.holoGlow ?? 1.0)));
    out.closeup.eyeStrength = Math.max(0, Math.min(1.5, Number(out.closeup.eyeStrength ?? 0.85)));
    out.closeup.patStrength = Math.max(0, Math.min(1.5, Number(out.closeup.patStrength ?? 0.85)));
    out.voice.volume = Math.max(0, Math.min(1, Number(out.voice.volume ?? 0.85)));
    return out;
  }

  const devConfigs = (() => {
    let parsed = {};
    try { parsed = JSON.parse(localStorage.getItem(DEVTOOLS_KEY) || "{}") || {}; } catch (_) {}
    return {
      arona: mergeDevConfig("arona", parsed.arona),
      plana: mergeDevConfig("plana", parsed.plana),
    };
  })();

  function getDevCfg(theme = state.theme) {
    return devConfigs[theme === "plana" ? "plana" : "arona"];
  }

  function saveDevConfigs() {
    try { localStorage.setItem(DEVTOOLS_KEY, JSON.stringify(devConfigs)); } catch (_) {}
    try { post({ type: "saveDevToolsConfig", config: devConfigs }); } catch (_) {}
  }
)HTML";

  html += R"HTML(
  const ShittimVoice = (() => {
    let audio = null;
    let blobUrl = null;
    let playToken = 0;
    let activeOnDone = null;
    let decodeCtx = null;
    let lipEnv = null;
    const LIP_FPS = 30;
    let lipSyncEnabled = false;

    function buildLipEnvelope(buf, myToken) {
      const Ctx = window.OfflineAudioContext || window.AudioContext || window.webkitAudioContext;
      if (!Ctx) return;
      try {
        if (!decodeCtx) {
          decodeCtx = window.OfflineAudioContext
            ? new window.OfflineAudioContext(1, 1, 22050)
            : new Ctx();
        }
        decodeCtx.decodeAudioData(buf.slice(0), (decoded) => {
          if (myToken !== playToken || !decoded || decoded.length === 0) return;
          const ch = decoded.getChannelData(0);
          const hop = Math.max(1, Math.floor(decoded.sampleRate / LIP_FPS));
          const n = Math.ceil(ch.length / hop);
          const env = new Float32Array(n);
          for (let i = 0; i < n; i++) {
            let sum = 0;
            const start = i * hop;
            const end = Math.min(ch.length, start + hop);
            for (let j = start; j < end; j++) sum += ch[j] * ch[j];
            const rms = Math.sqrt(sum / Math.max(1, end - start));
            env[i] = Math.max(0, Math.min(1, rms * 2.4));
          }
          lipEnv = env;
        }, () => {});
      } catch (_) {}
    }

    function resolveVoiceUrl(filename) {
      const clean = String(filename || "").replace(/^\/+/, "");
      if (clean.includes("/")) {
        return SHITTIM_BASE + clean.split("/").map(encodeURIComponent).join("/");
      }
      const lower = clean.toLowerCase();
      const folder = lower.startsWith("np0035") ? "plana"
        : lower.startsWith("arona") ? "arona"
        : (state.theme === "plana" ? "plana" : "arona");
      return SHITTIM_BASE + "voice/" + folder + "/" + encodeURIComponent(clean);
    }

    function revokeBlob() {
      if (blobUrl) { try { URL.revokeObjectURL(blobUrl); } catch (_) {} blobUrl = null; }
    }

    function play(filename, onDone = null, opts = null) {
      stop();
      const myToken = ++playToken;
      const cfg = getDevCfg();
      if (!filename || cfg.voice.muted || cfg.voice.volume <= 0.001) return false;
      activeOnDone = (typeof onDone === "function") ? onDone : null;
      const url = resolveVoiceUrl(filename);
      const vol = Math.max(0, Math.min(1, cfg.voice.volume));
      lipSyncEnabled = Boolean(opts && opts.lipSync);
      lipEnv = null;
      if (typeof ShittimBgm !== "undefined") ShittimBgm.setDucked(true);

      const finish = () => {
        if (myToken !== playToken) return;
        const cb = activeOnDone;
        activeOnDone = null;
        lipSyncEnabled = false;
        lipEnv = null;
        if (audio) { try { audio.onended = null; audio.onerror = null; } catch (_) {} audio = null; }
        revokeBlob();
        if (typeof ShittimBgm !== "undefined") ShittimBgm.setDucked(false);
        if (typeof cb === "function") cb("ended");
      };

      fetch(url)
        .then((res) => {
          if (!res.ok) throw new Error("HTTP " + res.status);
          return res.arrayBuffer();
        })
        .then((buf) => {
          if (myToken !== playToken) return;
          if (lipSyncEnabled) buildLipEnvelope(buf, myToken);
          const blob = new Blob([buf], { type: "audio/ogg" });
          blobUrl = URL.createObjectURL(blob);
          const a = new Audio(blobUrl);
          a.volume = vol;
          a.onended = finish;
          a.onerror = finish;
          audio = a;
          const p = a.play();
          if (p && typeof p.catch === "function") p.catch(finish);
        })
        .catch(finish);
      return true;
    }

    function isLipSyncActive() {
      return Boolean(lipSyncEnabled && audio && !audio.paused && !audio.ended);
    }

    function getLipLevel() {
      if (!isLipSyncActive() || !lipEnv || lipEnv.length === 0) return 0;
      const idx = Math.floor((audio.currentTime || 0) * LIP_FPS);
      if (idx < 0 || idx >= lipEnv.length) return 0;
      return lipEnv[idx];
    }

    function sync() {
      const cfg = getDevCfg();
      if (cfg.voice.muted) { stop(true, "muted"); return; }
      if (audio) audio.volume = Math.max(0, Math.min(1, cfg.voice.volume));
    }

    function stop(notifyDone = false, reason = "stopped") {
      playToken++;
      const cb = activeOnDone;
      activeOnDone = null;
      lipSyncEnabled = false;
      lipEnv = null;
      if (typeof ShittimBgm !== "undefined") ShittimBgm.setDucked(false);
      if (audio) {
        try { audio.onended = null; audio.onerror = null; audio.pause(); audio.src = ""; } catch (_) {}
        audio = null;
      }
      revokeBlob();
      if (notifyDone && typeof cb === "function") cb(reason);
    }

    document.addEventListener("visibilitychange", () => { if (document.hidden) stop(true, "hidden"); });

    return { play, sync, stop, isLipSyncActive, getLipLevel };
  })();
)HTML";

  html += R"HTML(  const ShittimBgm = (() => {
    let audio = null;
    let blobUrl = null;
    let activeTrackId = "";
    let loadToken = 0;
    let fadeRaf = 0;
    let ducked = false;
    let studioPaused = false;
    let waitingUnlock = false;

    function resolveTrackId(id) {
      return SHITTIM_BGM_TRACKS[id] ? id : "aoharu";
    }

    function targetVolume() {
      if (!state.bgmEnabled || studioPaused || document.hidden) return 0;
      const base = Math.max(0, Math.min(1, Number(state.bgmVolume ?? 0.35)));
      return ducked ? base * 0.45 : base;
    }

    function stopFade() {
      if (fadeRaf) { cancelAnimationFrame(fadeRaf); fadeRaf = 0; }
    }

    function fadeTo(target, durationMs = 280, onDone = null) {
      stopFade();
      if (!audio) { if (onDone) onDone(); return; }
      const startVol = audio.volume;
      const endVol = Math.max(0, Math.min(1, target));
      if (durationMs <= 16 || Math.abs(endVol - startVol) < 0.004) {
        audio.volume = endVol;
        if (onDone) onDone();
        return;
      }
      const t0 = performance.now();
      const cur = audio;
      const step = (now) => {
        if (audio !== cur) return;
        const k = Math.max(0, Math.min(1, (now - t0) / durationMs));
        cur.volume = Math.max(0, Math.min(1, startVol + (endVol - startVol) * k));
        if (k < 1) { fadeRaf = requestAnimationFrame(step); }
        else { fadeRaf = 0; if (onDone) onDone(); }
      };
      fadeRaf = requestAnimationFrame(step);
    }

    function disarmUnlock() {
      if (!waitingUnlock) return;
      waitingUnlock = false;
      window.removeEventListener("pointerdown", onFirstGesture, true);
      window.removeEventListener("keydown", onFirstGesture, true);
    }

    function onFirstGesture() {
      disarmUnlock();
      if (state.bgmEnabled && !studioPaused && !document.hidden) {
        if (audio) {
          const p = audio.play();
          if (p && typeof p.then === "function") {
            p.then(() => fadeTo(targetVolume(), 320)).catch(() => {});
          }
        } else {
          loadTrack(state.bgmTrack);
        }
      }
    }

    function armUnlock() {
      if (waitingUnlock) return;
      waitingUnlock = true;
      window.addEventListener("pointerdown", onFirstGesture, true);
      window.addEventListener("keydown", onFirstGesture, true);
    }

    function disposeAudio() {
      stopFade();
      if (audio) {
        try { audio.onerror = null; audio.oncanplay = null; audio.pause(); audio.src = ""; } catch (_) {}
        audio = null;
      }
      if (blobUrl) { try { URL.revokeObjectURL(blobUrl); } catch (_) {} blobUrl = null; }
    }

    function loadTrack(trackId = state.bgmTrack) {
      const id = resolveTrackId(trackId);
      const entry = SHITTIM_BGM_TRACKS[id];
      if (!state.bgmEnabled || !entry) {
        activeTrackId = id;
        if (audio) fadeTo(0, 200, () => { if (!state.bgmEnabled && audio) audio.pause(); });
        return;
      }
      if (audio && activeTrackId === id && audio.src) {
        if (!studioPaused && !document.hidden && audio.paused) {
          const p = audio.play();
          if (p && typeof p.then === "function") {
            p.then(() => fadeTo(targetVolume(), 280)).catch(() => armUnlock());
          }
        } else {
          fadeTo(targetVolume(), 240);
        }
        return;
      }
      const token = ++loadToken;
      const startNext = () => {
        if (token !== loadToken) return;
        disposeAudio();
        activeTrackId = id;
        fetch(SHITTIM_BASE + entry.file)
          .then((res) => {
            if (!res.ok) throw new Error("HTTP " + res.status);
            return res.blob();
          })
          .then((blob) => {
            if (token !== loadToken || !state.bgmEnabled) return;
            blobUrl = URL.createObjectURL(blob);
            const a = new Audio(blobUrl);
            a.loop = true;
            a.preload = "auto";
            a.volume = 0;
            a.onerror = () => {
              if (token !== loadToken) return;
              if (audio === a) disposeAudio();
            };
            audio = a;
            if (!state.bgmEnabled || studioPaused || document.hidden) return;
            const p = a.play();
            if (p && typeof p.then === "function") {
              p.then(() => { if (token === loadToken) fadeTo(targetVolume(), 380); })
               .catch(() => { if (token === loadToken) armUnlock(); });
            } else {
              fadeTo(targetVolume(), 380);
            }
          })
          .catch(() => {
            if (token === loadToken) disposeAudio();
          });
      };
      if (audio && !audio.paused && audio.volume > 0.01) {
        fadeTo(0, 220, startNext);
      } else {
        startNext();
      }
    }

    function syncUi() {
      const id = resolveTrackId(state.bgmTrack);
      const btn = document.getElementById("btnShittimBgm");
      if (btn) {
        btn.classList.toggle("on", state.bgmEnabled);
        btn.setAttribute("aria-pressed", state.bgmEnabled ? "true" : "false");
        btn.title = state.bgmEnabled ? "Shittim Chest BGM: On (click to mute)" : "Shittim Chest BGM: Off (click to enable)";
      }
      const pct = Math.round(state.bgmVolume * 100) + "%";
      ["dtBgmTrack", "setBgmTrack"].forEach((k) => { const n = document.getElementById(k); if (n) n.value = id; });
      const bgmMuteEl = document.getElementById("setBgmMute");
      if (bgmMuteEl) bgmMuteEl.checked = !state.bgmEnabled;
      ["dtBgmVol", "setBgmVol"].forEach((k) => { const n = document.getElementById(k); if (n) n.value = String(state.bgmVolume); });
      ["dtBgmVolVal", "setBgmVolVal"].forEach((k) => { const n = document.getElementById(k); if (n) n.textContent = pct; });
    }

    function setTrack(trackId, persist = true) {
      state.bgmTrack = resolveTrackId(trackId);
      if (persist) persistUiPref("shittim_bgm_track", state.bgmTrack);
      syncUi();
      if (state.bgmEnabled) loadTrack(state.bgmTrack);
      else disposeAudio();
    }

    function setEnabled(enabled, persist = true) {
      state.bgmEnabled = Boolean(enabled);
      if (persist) persistUiPref("shittim_bgm_enabled", state.bgmEnabled ? "on" : "off");
      syncUi();
      if (state.bgmEnabled) {
        loadTrack(state.bgmTrack);
      } else {
        disarmUnlock();
        fadeTo(0, 200, () => { if (!state.bgmEnabled) disposeAudio(); });
      }
    }

    function setVolume(vol, persist = true) {
      const v = Math.max(0, Math.min(1, Number(vol) || 0));
      state.bgmVolume = v;
      if (persist) persistUiPref("shittim_bgm_vol", String(v), { debounceMs: 180 });
      syncUi();
      if (audio && !audio.paused) {
        stopFade();
        audio.volume = targetVolume();
      }
    }

    function setDucked(flag) {
      const next = Boolean(flag);
      if (ducked === next) return;
      ducked = next;
      if (audio && !audio.paused && state.bgmEnabled) {
        fadeTo(targetVolume(), next ? 160 : 320);
      }
    }

    function pauseForStudio() {
      studioPaused = true;
      disarmUnlock();
      if (audio && !audio.paused) {
        fadeTo(0, 180, () => { if (studioPaused && audio) audio.pause(); });
      }
    }

    function resumeFromStudio() {
      if (!studioPaused) return;
      studioPaused = false;
      if (state.bgmEnabled && !document.hidden) loadTrack(state.bgmTrack);
    }

    document.addEventListener("visibilitychange", () => {
      if (document.hidden) {
        if (audio && !audio.paused) audio.pause();
      } else if (state.bgmEnabled && !studioPaused) {
        loadTrack(state.bgmTrack);
      }
    });

    return { loadTrack, setTrack, setEnabled, setVolume, setDucked, pauseForStudio, resumeFromStudio, syncUi };
  })();

  const el = (id) => document.getElementById(id);
  const grid = el("charGrid");
  const countPill = el("countPill");
  const searchInput = el("searchInput");
  const searchClear = el("searchClear");
  const sortSelect = el("sortSelect");
  const gpuSelect = el("gpuSelect");
  const ctxMenu = el("ctxMenu");
  const ctxViewSub = el("ctxViewSub");
  const drawer = el("inspectorDrawer");
  const backdrop = el("backdrop");
  const spineHost = el("spineHost");
  const stageLayout = el("stageLayout");
  const stageInteract = el("stageInteract");
  const workspacePanel = el("workspacePanel");
  const panelResizer = el("panelResizer");

  function post(msg) {
    if (window.chrome && window.chrome.webview) {
      window.chrome.webview.postMessage(msg);
    }
  }

  function esc(s) {
    return String(s || "").replace(/[&<>"']/g, (m) =>
      ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[m])
    );
  }

  function showToast(text, kind = "info", actionPath = "") {
    const stack = el("toastStack");
    const t = document.createElement("div");
    t.className = "toast " + kind;
    const span = document.createElement("span");
    span.textContent = text;
    t.appendChild(span);
    if (actionPath) {
      const b = document.createElement("button");
      b.type = "button";
      b.className = "btn sm";
      b.textContent = "Open";
      b.addEventListener("click", () => { post({ type: "openPath", path: actionPath }); t.remove(); });
      t.appendChild(b);
    }
    stack.appendChild(t);
    setTimeout(() => { t.style.opacity = "0"; t.style.transition = "opacity 0.18s"; setTimeout(() => t.remove(), 200); }, 4200);
  }

  function applyBubbleConfig() {
    const devCfg = getDevCfg();
    const cfg = devCfg.closeup;
    const stCfg = devCfg.stage;
    const b = el("speechBubble");
    if (!b) return;
    b.style.display = cfg.showBubble ? "" : "none";
    const bx = Number(cfg.bubbleX) || 0;
    const by = Number(cfg.bubbleY) || 0;
    if (state.subtitleStyle === "comic" && typeof ShittimSpine !== "undefined" && ShittimSpine.getBubbleAnchor) {
      const speaker = (b.dataset.speaker || (state.theme === "plana" ? "plana" : "arona")).toLowerCase();
      const anchor = ShittimSpine.getBubbleAnchor(speaker);
      if (anchor) {
        const isRoom = anchor.mode === "classroom";
        const vFile = isRoom ? (b.dataset.voiceFile || "") : "";
        const vCfg = (vFile && devCfg.classroomBubbles && devCfg.classroomBubbles[vFile]) ? devCfg.classroomBubbles[vFile] : null;
        const offX = isRoom ? ((Number(stCfg.bubbleX) || 0) + (vCfg ? (Number(vCfg.x) || 0) : 0)) : bx;
        const offY = isRoom ? ((Number(stCfg.bubbleY) || 0) + (vCfg ? (Number(vCfg.y) || 0) : 0)) : by;
        const effSide = (vCfg && (vCfg.side === "left" || vCfg.side === "right")) ? vCfg.side : (stCfg.bubbleSide || "auto");
        let tail = anchor.tail || "top";
        let ax = anchor.x;
        if (isRoom && (effSide === "left" || effSide === "right")) {
          const forceRight = effSide === "right";
          tail = forceRight ? "left" : "right";
          ax = forceRight ? (anchor.rightX ?? anchor.x) : (anchor.leftX ?? anchor.x);
        }
        b.dataset.bubbleMode = anchor.mode;
        b.dataset.tail = tail;
        b.style.left = Math.round(ax + offX) + "px";
        b.style.top = Math.round(anchor.y + offY) + "px";
        if (!isRoom) {
          b.style.transform = "translate(-50%, 0)";
        } else if (tail === "right") {
          b.style.transform = "translate(-100%, -50%)";
        } else {
          b.style.transform = "translate(0, -50%)";
        }
        return;
      }
    }
    delete b.dataset.bubbleMode;
    delete b.dataset.tail;
    b.style.left = "";
    b.style.top = "";
    b.style.transform = (bx || by) ? `translate(${bx}px, ${by}px)` : "";
  }

  let speechHideTimer = 0;

  function hideSpeech(delayMs = 0) {
    if (speechHideTimer) { clearTimeout(speechHideTimer); speechHideTimer = 0; }
    const doHide = () => {
      speechHideTimer = 0;
      const b = el("speechBubble");
      if (b) b.classList.add("is-hidden");
    };
    if (delayMs > 0) speechHideTimer = setTimeout(doHide, delayMs);
    else doHide();
  }

  function setSpeech(text, speaker = null, voiceFile = "") {
    if (speechHideTimer) { clearTimeout(speechHideTimer); speechHideTimer = 0; }
    const resolvedSpeaker = speaker || (state.theme === "plana" ? "Plana" : "Arona");
    const b = el("speechBubble");
    el("speechSpeaker").textContent = resolvedSpeaker;
    el("speechText").textContent = text || "";
    if (b) {
      b.dataset.speaker = resolvedSpeaker.toLowerCase() === "plana" ? "plana" : "arona";
      if (voiceFile) b.dataset.voiceFile = voiceFile;
      else delete b.dataset.voiceFile;
    }
    if (!text) {
      applyBubbleConfig();
      if (b) b.classList.add("is-hidden");
      return;
    }
    if (b) {
      b.style.transition = "none";
      b.classList.add("is-hidden");
      applyBubbleConfig();
      void b.offsetWidth;
      b.style.transition = "";
      b.classList.remove("is-hidden");
    } else {
      applyBubbleConfig();
    }
  }

  function setClassroomVoiceSpeech(voiceFile) {
    if (!voiceFile) return false;
    const sub = CLASSROOM_VOICE_SUBTITLES[voiceFile];
    if (!sub) return false;
    const lower = String(voiceFile).toLowerCase();
    const speaker = lower.startsWith("np0035_") ? "Plana" : (lower.startsWith("arona_") ? "Arona" : null);
    setSpeech(sub, speaker, voiceFile);
    return true;
  }

  function updateLiveStatus(statusText) {
    const b = el("liveFpsBadge");
    if (b) b.textContent = statusText || "";
  }

  function setDefaultSpeech() {
    hideSpeech(0);
  }

)HTML";

  html += R"HTML(  // Lazy Spine 4.2.33 Classroom Backdrop + 3-Beat Hologram Transition + Hold-to-Look/Pat/Talk
  const ShittimSpine = (() => {
    const LOOK_HOLD_MS = 180;
    const LOOK_DRAG_PX = 8;
    let runtimePromise = null;
    let loadToken = 0;
    let closeToken = 0;
    let talkToken = 0;
    let talkResetTimer = 0;
    let canvas = null;
    let gl = null;
    let shader = null;
    let holoComp = null;
    let holoFbo = null;
    let holoTri = null;
    let holoScratchVerts = new Float32Array(512);
    let batcher = null;
    let renderer = null;
    let assetManager = null;
    let closeAssetManager = null;
    let mvp = null;
    let closeMvp = null;
    let tmpVec = null;
    let skeleton = null;
    let animState = null;
    let isPma = false;
    let bounds = { x: -1601, y: -159, w: 3194, h: 2234 };
    let charFocus = { x: -580, y: 420 };
    let bgSlotNames = new Set();
    let idleAnim = "Idle_00";
    let touchMAnim = null;
    let touchAAnim = null;
    const lastIdleByTheme = { arona: null, plana: null };

    // Close-up (_spr) + Hologram state
    let closeSkeleton = null;
    let closeAnimState = null;
    let closeIsPma = false;
    let closeBounds = { x: -560, y: -820, w: 1120, h: 2170 };
    let closeThemeLoaded = "";
    let closeLoadPromise = null;
    let closeFailed = false;
    let closeMode = "idle"; // "idle" | "react" | "demat" | "mat" | "active" | "exiting"
    let closeAlpha = 0;
    let holoMix = 0;
    let holoGlowAmt = 0;
    let holoPhaseStart = 0;
    let holoClock = 0;
    let seatedHoloMix = 0;
    let seatedHoloGlow = 0;
    let seatedAlpha = 1;
    let closeExitTimer = 0;
    let transitionTimer = 0;
    let closeScreenRect = null;
    let camAnchorX = 0.22;
    let pointerNormX = 0;
    let pointerNormY = 0;
    let eyeLerpX = 0;
    let eyeLerpY = 0;
    let patLerpX = 0;
    let patLerpY = 0;
    let touchEyeBone = null;
    let touchPointBone = null;
    let activeExpr = "";
    let patting = false;
    let patPointerId = -1;
    let looking = false;
    let lookPointerId = -1;
    let pendingHold = null;
    let talkIdx = 0;
    let closeSpeaking = false;
    let workInPending = false;

    let rafId = 0;
    let lastDraw = 0;
    let lastStep = 0;
    let scrollThrottleUntil = 0;
    let motionBoostUntil = 0;
    let stageCenterAnim = null;
    let windowFocused = document.hasFocus();
    let studioPaused = false;
    let ready = false;
    let onStateChanged = () => {};

    function ensureRuntime() {
      if (window.spine) return Promise.resolve(window.spine);
      if (runtimePromise) return runtimePromise;
      runtimePromise = new Promise((resolve, reject) => {
        const s = document.createElement("script");
        s.src = SPINE_JS_URL;
        s.async = true;
        s.onload = () => (window.spine ? resolve(window.spine) : reject(new Error("Spine runtime unavailable")));
        s.onerror = () => { runtimePromise = null; reject(new Error("Failed to load Spine runtime")); };
        document.head.appendChild(s);
      });
      return runtimePromise;
    }

    function stopLoop() {
      if (rafId) { cancelAnimationFrame(rafId); rafId = 0; }
    }

    function clearPendingHold() {
      if (pendingHold && pendingHold.timer) clearTimeout(pendingHold.timer);
      pendingHold = null;
    }

    let companionIdleAnim = null;
    let companionProfile = null;
    let companionSlotNames = new Set();
    let idleVoiceToken = 0;
    let idleVoiceTimer = 0;
    let idleFollowUpTimer = 0;
    let lastIdleVoice = "";
    let idleLoopCount = 0;
    let idleTargetLoops = 0;
    let idleVoiceBusy = false;
    let idleWaitingForLoop = false;

    function clearIdleVoiceTimers() {
      idleVoiceToken++;
      idleVoiceBusy = false;
      idleWaitingForLoop = false;
      idleLoopCount = 0;
      if (idleVoiceTimer) { clearTimeout(idleVoiceTimer); idleVoiceTimer = 0; }
      if (idleFollowUpTimer) { clearTimeout(idleFollowUpTimer); idleFollowUpTimer = 0; }
      if (closeMode === "idle") hideSpeech(0);
    }

    function computeCompanionSlots(skelData, baseIdle, compAnim) {
      const out = new Set();
      if (!window.spine || !skelData || !compAnim) return out;
      try {
        const sp = window.spine;
        const probe = new sp.Skeleton(skelData);
        const st = new sp.AnimationState(new sp.AnimationStateData(skelData));
        const baseVis = new Set();

        // Sample baseIdle (Arona) alone across its timeline so none of her slots ever leak into pink
        const baseObj = baseIdle ? skelData.findAnimation(baseIdle) : null;
        if (baseObj) {
          probe.setToSetupPose();
          st.clearTracks();
          st.setAnimation(0, baseIdle, true);
          const steps = 6;
          const stepDt = Math.max(0.05, (baseObj.duration || 2.0) / steps);
          for (let k = 0; k < steps; k++) {
            if (k > 0) st.update(stepDt);
            st.apply(probe);
            for (const s of probe.slots) {
              if (s.getAttachment() && s.color.a > 0.01) baseVis.add(s.data.name);
            }
          }
        }

        // Now sample compAnim (Plana) strictly alone without baseIdle
        const compObj = skelData.findAnimation(compAnim);
        if (compObj) {
          probe.setToSetupPose();
          st.clearTracks();
          st.setAnimation(0, compAnim, true);
          st.update(0.05);
          st.apply(probe);
          for (const s of probe.slots) {
            const nm = s.data.name;
            if (s.getAttachment() && s.color.a > 0.01 && !baseVis.has(nm) && !bgSlotNames.has(nm)) {
              out.add(nm);
            }
          }
        }
      } catch (_) {}
      return out;
    }

    function rollCompanionIdle(themeName, skelData) {
      companionIdleAnim = null;
      companionProfile = null;
      companionSlotNames = new Set();
      const tCfg = SHITTIM_THEMES[themeName];
      const prof = tCfg && tCfg.idleVoices && tCfg.idleVoices[idleAnim];
      const comps = prof && Array.isArray(prof.companions) ? prof.companions : [];
      if (comps.length && skelData) {
        const roll = Math.random();
        let acc = 0;
        for (const c of comps) {
          if (!c || !c.anim || !skelData.findAnimation(c.anim)) continue;
          acc += Number(c.chance) || 0;
          if (roll < acc) {
            companionIdleAnim = c.anim;
            companionProfile = c;
            break;
          }
        }
      }
      if (companionIdleAnim && skelData) {
        companionSlotNames = computeCompanionSlots(skelData, idleAnim, companionIdleAnim);
      }
      if (animState) {
        if (companionIdleAnim && closeMode === "idle") animState.setAnimation(4, companionIdleAnim, true);
        else animState.clearTrack(4);
      }
    }

    function pickIdleVoiceFrom(arr) {
      const cands = arr.length > 1 ? arr.filter((v) => v !== lastIdleVoice) : arr;
      const v = cands[Math.floor(Math.random() * cands.length)];
      lastIdleVoice = v;
      return v;
    }

    function rollIdleTargetLoops(prof) {
      const minL = Math.max(1, Math.round(Number(prof.loopMin) || 2));
      const maxL = Math.max(minL, Math.round(Number(prof.loopMax) || 3));
      return minL + Math.floor(Math.random() * (maxL - minL + 1));
    }

    let idlePendingIsFirst = true;

    function startIdleTalkDelay(isFirst) {
      if (idleVoiceTimer) { clearTimeout(idleVoiceTimer); idleVoiceTimer = 0; }
      if (!ready || !state.liveEnabled || closeMode !== "idle" || !skeleton) return;
      const tCfg = SHITTIM_THEMES[state.theme];
      const prof = tCfg && tCfg.idleVoices && tCfg.idleVoices[idleAnim];
      if (!prof) return;
      const activeComp = (companionProfile && companionIdleAnim === companionProfile.anim) ? companionProfile : null;
      const inPool = (activeComp && Array.isArray(activeComp.inPool) && activeComp.inPool.length)
        ? activeComp.inPool
        : (Array.isArray(prof.inPool) ? prof.inPool : (Array.isArray(prof.pool) ? prof.pool : []));
      const talkPool = (activeComp && Array.isArray(activeComp.talkPool) && activeComp.talkPool.length)
        ? activeComp.talkPool
        : (Array.isArray(prof.talkPool) ? prof.talkPool : inPool);
      const activePool = isFirst ? (inPool.length ? inPool : talkPool) : (talkPool.length ? talkPool : inPool);
      if (!activePool.length) return;
      const myToken = idleVoiceToken;
      const canPlay = () => myToken === idleVoiceToken && ready && state.liveEnabled && closeMode === "idle" && !document.hidden && !studioPaused;

      const resolveDelayMs = (v) => {
        if (Array.isArray(v) && v.length >= 2) {
          const lo = Math.max(0, Number(v[0]) || 0);
          const hi = Math.max(lo, Number(v[1]) || lo);
          return lo + Math.floor(Math.random() * (hi - lo + 1));
        }
        return Math.max(0, Number(v) || 0);
      };

      const pick = pickIdleVoiceFrom(activePool);
      const seq = Array.isArray(pick) ? pick.filter(Boolean) : (pick ? [pick] : []);
      if (!seq.length) return;
      const pickKey = seq[0];
      let delayMs = 0;
      if (isFirst) {
        if (prof.inDelays && prof.inDelays[pickKey] != null) delayMs = resolveDelayMs(prof.inDelays[pickKey]);
        else if (prof.inDelayMs != null) delayMs = resolveDelayMs(prof.inDelayMs);
        else if (prof.fastInVoice && pickKey === prof.fastInVoice) delayMs = resolveDelayMs(prof.fastDelayMs || 2000);
        else if (prof.normalDelayMs != null) delayMs = resolveDelayMs(prof.normalDelayMs);
      } else {
        if (prof.talkDelays && prof.talkDelays[pickKey] != null) delayMs = resolveDelayMs(prof.talkDelays[pickKey]);
        else if (prof.talkDelayMs != null) delayMs = resolveDelayMs(prof.talkDelayMs);
        else if (prof.normalDelayMs != null) delayMs = resolveDelayMs(prof.normalDelayMs);
      }

      idleWaitingForLoop = false;
      idlePendingIsFirst = !!isFirst;
      const executePlay = () => {
        idleVoiceTimer = 0;
        if (!canPlay()) return;
        idleVoiceBusy = true;
        const finishCycle = (immediate = false) => {
          if (myToken !== idleVoiceToken) return;
          idleVoiceBusy = false;
          idleLoopCount = 0;
          idleTargetLoops = rollIdleTargetLoops(prof);
          idleWaitingForLoop = true;
          hideSpeech(immediate ? 0 : 350);
        };
)HTML";

  html += R"HTML(        const comp = companionProfile;
        const hasDuo = isFirst && comp && companionIdleAnim === comp.anim && Array.isArray(comp.followUpPool) && comp.followUpPool.length;
        const onAronaDone = () => {
          if (!canPlay()) { idleVoiceBusy = false; hideSpeech(0); return; }
          if (hasDuo && !getDevCfg().voice.muted) {
            const fPick = comp.followUpPool[Math.floor(Math.random() * comp.followUpPool.length)];
            idleFollowUpTimer = setTimeout(() => {
              idleFollowUpTimer = 0;
              if (!canPlay()) { idleVoiceBusy = false; hideSpeech(0); return; }
              const ok = ShittimVoice.play(fPick, (reason) => finishCycle(reason === "muted" || reason === "hidden"));
              if (ok) setClassroomVoiceSpeech(fPick);
              else finishCycle(true);
            }, Math.max(0, Number(comp.followUpGapMs) || 350));
          } else {
            finishCycle(getDevCfg().voice.muted);
          }
        };
        const seqGapMs = Math.max(0, Number(prof.seqGapMs) || 350);
        const playSeq = (idx) => {
          if (!canPlay()) { idleVoiceBusy = false; hideSpeech(0); return; }
          if (idx >= seq.length) { onAronaDone(); return; }
          const nextStep = (reason) => {
            if (!canPlay()) { idleVoiceBusy = false; hideSpeech(0); return; }
            if (reason === "muted" || reason === "hidden") { finishCycle(true); return; }
            if (idx + 1 >= seq.length) { onAronaDone(); return; }
            idleFollowUpTimer = setTimeout(() => {
              idleFollowUpTimer = 0;
              playSeq(idx + 1);
            }, seqGapMs);
          };
          const started = ShittimVoice.play(seq[idx], nextStep);
          if (started) setClassroomVoiceSpeech(seq[idx]);
          else nextStep();
        };
        playSeq(0);
      };

      if (delayMs > 0) {
        idleVoiceTimer = setTimeout(executePlay, delayMs);
      } else {
        executePlay();
      }
    }

    function onClassroomIdleLoopComplete(entry) {
      if (!entry || entry.trackIndex !== 1 || !entry.animation || entry.animation.name !== idleAnim) return;
      if (!ready || !state.liveEnabled || closeMode !== "idle" || document.hidden || studioPaused) return;
      const tCfg = SHITTIM_THEMES[state.theme];
      const prof = tCfg && tCfg.idleVoices && tCfg.idleVoices[idleAnim];
      if (!prof || idleVoiceBusy) return;
      if (idleWaitingForLoop) {
        idleLoopCount++;
        if (idleLoopCount >= (idleTargetLoops || 2)) {
          startIdleTalkDelay(false);
        }
      } else if (!idleVoiceTimer) {
        startIdleTalkDelay(idlePendingIsFirst);
      }
    }

    function scheduleClassroomIdleVoices() {
      clearIdleVoiceTimers();
      if (!ready || !state.liveEnabled || closeMode !== "idle" || !skeleton) return;
      startIdleTalkDelay(true);
    }

    function clearCloseTimers() {
      if (transitionTimer) { clearTimeout(transitionTimer); transitionTimer = 0; }
      if (closeExitTimer) { clearTimeout(closeExitTimer); closeExitTimer = 0; }
      if (talkResetTimer) { clearTimeout(talkResetTimer); talkResetTimer = 0; }
      clearVoiceCues();
      clearBlinkTimer();
      clearIdleVoiceTimers();
      clearPendingHold();
    }

    function updateHitboxOverlay() {
      const ov = el("hitboxOverlay");
      if (!ov) return;
      const cfg = getDevCfg().hitboxes;
      const show = Boolean(cfg.show && ready && closeScreenRect && (closeMode === "active" || closeMode === "mat"));
      ov.classList.toggle("show", show);
      if (!show) return;
      const applyBox = (boxEl, hb) => {
        const r = getHitboxRect(hb);
        if (!r || !boxEl) return;
        boxEl.style.left = r.x0 + "px";
        boxEl.style.top = r.y0 + "px";
        boxEl.style.width = Math.max(8, r.x1 - r.x0) + "px";
        boxEl.style.height = Math.max(8, r.y1 - r.y0) + "px";
      };
      applyBox(el("hbPatBox"), cfg.pat);
      applyBox(el("hbTalkBox"), cfg.talk);
    }

    function getHitboxRect(hb) {
      if (!closeScreenRect || !hb) return null;
      const w = closeScreenRect.x1 - closeScreenRect.x0;
      const h = closeScreenRect.y1 - closeScreenRect.y0;
      return {
        x0: closeScreenRect.x0 + hb.x * w,
        y0: closeScreenRect.y0 + hb.y * h,
        x1: closeScreenRect.x0 + (hb.x + hb.w) * w,
        y1: closeScreenRect.y0 + (hb.y + hb.h) * h,
      };
    }

    function pointInRect(px, py, r) {
      return Boolean(r && px >= r.x0 && px <= r.x1 && py >= r.y0 && py <= r.y1);
    }

    function disposeCloseUp() {
      closeToken++;
      talkToken++;
      closeSpeaking = false;
      workInPending = false;
      talkIdx = 0;
      clearCloseTimers();
      ShittimVoice.stop();
      closeLoadPromise = null;
      closeFailed = false;
      closeThemeLoaded = "";
      closeMode = "idle";
      closeAlpha = 0;
      holoMix = 0;
      holoGlowAmt = 0;
      seatedHoloMix = 0;
      seatedHoloGlow = 0;
      seatedAlpha = 1;
      closeScreenRect = null;
      eyeLerpX = 0;
      eyeLerpY = 0;
      patLerpX = 0;
      patLerpY = 0;
      pointerNormX = 0;
      pointerNormY = 0;
      activeExpr = "";
      patting = false;
      patPointerId = -1;
      looking = false;
      lookPointerId = -1;
      touchEyeBone = null;
      touchPointBone = null;
      closeSkeleton = null;
      closeAnimState = null;
      try { if (closeAssetManager) closeAssetManager.dispose(); } catch (_) {}
      closeAssetManager = null;
      const b = el("speechBubble");
      if (b) b.style.opacity = "";
      updateStageHint();
      updateHitboxOverlay();
      onStateChanged();
    }

    function updateStageHint() {
      const hint = el("stageHint");
      if (!hint) return;
      if (!state.liveEnabled) hint.textContent = "Click classroom to talk";
      else if (closeMode === "active" || closeMode === "mat") hint.textContent = "Pat head · tap body to talk · hold to look · Alt+D DevTools";
      else hint.textContent = "Click character to materialize";
    }

    function shouldRun() {
      const focusOk = state.liveMode === "always" ? true : windowFocused;
      return state.liveEnabled && ready && !document.hidden && focusOk && !studioPaused && !!gl;
    }

    function getClassroomFps() {
      const v = Number(state.classroomFps);
      return (v === 0 || v === 30 || v === 60) ? v : 60;
    }

    function syncLoop() {
      const fps = getClassroomFps();
      if (shouldRun()) {
        if (!rafId) {
          lastStep = performance.now();
          lastDraw = 0;
          rafId = requestAnimationFrame(tick);
        }
        updateLiveStatus(fps === 0 ? "Unlimited FPS" : `${fps} FPS`);
      } else {
        stopLoop();
        if (state.liveEnabled && ready) {
          updateLiveStatus("Paused");
        }
      }
    }

    let cachedStageCenterNorm = 0.22;
    let stageCenterDirty = true;
)HTML";

  html += R"HTML(    const invalidateStageCenter = () => { stageCenterDirty = true; };
    window.addEventListener("resize", invalidateStageCenter);
    if (typeof ResizeObserver === "function" && stageInteract) {
      try { new ResizeObserver(invalidateStageCenter).observe(stageInteract); } catch (_) {}
    }

    function easeOutCubicBezier(t) {
      if (t <= 0) return 0;
      if (t >= 1) return 1;
      const x1 = 0.22, y1 = 1.0, x2 = 0.36, y2 = 1.0;
      const cx = 3 * x1, bx = 3 * (x2 - x1) - cx, ax = 1 - cx - bx;
      const cy = 3 * y1, by = 3 * (y2 - y1) - cy, ay = 1 - cy - by;
      let u = t;
      for (let i = 0; i < 5; i++) {
        const x = ((ax * u + bx) * u + cx) * u - t;
        const dx = (3 * ax * u + 2 * bx) * u + cx;
        if (Math.abs(x) < 1e-5 || Math.abs(dx) < 1e-6) break;
        u = Math.max(0, Math.min(1, u - x / dx));
      }
      return ((ay * u + by) * u + cy) * u;
    }

    function boostMotion(ms = 360) {
      motionBoostUntil = Math.max(motionBoostUntil, performance.now() + ms);
      syncLoop();
    }

    function getStageCenterNorm() {
      if (window.innerWidth <= 960 || state.cleanUiMode) return 0.5;
      if (state.panelCollapsed) return 0.48;
      if (stageCenterDirty) {
        stageCenterDirty = false;
        const r = stageInteract.getBoundingClientRect();
        cachedStageCenterNorm = (r.width > 40 && window.innerWidth > 0)
          ? Math.max(0.14, Math.min(0.5, (r.left + r.width * 0.5) / window.innerWidth))
          : 0.22;
      }
      return cachedStageCenterNorm;
    }

    function resizeCanvas() {
      if (!canvas || !gl) return null;
      const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
      const cw = Math.max(1, Math.round(window.innerWidth * dpr));
      const ch = Math.max(1, Math.round(window.innerHeight * dpr));
      if (canvas.width !== cw || canvas.height !== ch) {
        canvas.width = cw;
        canvas.height = ch;
      }
      gl.viewport(0, 0, cw, ch);
      return { cw, ch };
    }

    // Fixed shared opaque classroom interior rect so Arona Daytime & Plana Nighttime stay pixel-locked
    // in the exact same position with zero left/right gaps across all idles and window aspect ratios.
    const CLASSROOM_STAGE_BOUNDS = { x: -1440, y: -60, w: 2880, h: 1980 };

    let lastRoomCam = null;
    let hitVertsBuf = new Float32Array(256);

    function pointInTri(px, py, ax, ay, bx, by, cx, cy) {
      const d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
      const d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
      const d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
      const hasNeg = (d1 < 0) || (d2 < 0) || (d3 < 0);
      const hasPos = (d1 > 0) || (d2 > 0) || (d3 > 0);
      return !(hasNeg && hasPos);
    }

    function hitTestClassroomCharacter(clientX, clientY) {
      if (!skeleton || !lastRoomCam || !canvas) return true;
      if (!bgSlotNames || bgSlotNames.size === 0) return true;
      const sp = window.spine;
      if (!sp) return true;
      const rect = canvas.getBoundingClientRect();
      if (rect.width <= 0 || rect.height <= 0) return false;
      const nx = (clientX - rect.left) / rect.width;
      const ny = 1 - (clientY - rect.top) / rect.height;
      const wx = lastRoomCam.camX + nx * lastRoomCam.viewW;
      const wy = lastRoomCam.camY + ny * lastRoomCam.viewH;
      const pad = 10;
      const slots = skeleton.drawOrder || skeleton.slots;
      for (let i = slots.length - 1; i >= 0; i--) {
        const s = slots[i];
        if (!s || !s.color || s.color.a <= 0.01 || !s.data || bgSlotNames.has(s.data.name)) continue;
        const att = s.getAttachment();
        if (!att) continue;
        if (sp.MeshAttachment && att instanceof sp.MeshAttachment) {
          const len = att.worldVerticesLength || 0;
          if (len < 6) continue;
          if (hitVertsBuf.length < len) hitVertsBuf = new Float32Array(len);
          att.computeWorldVertices(s, 0, len, hitVertsBuf, 0, 2);
          let minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
          for (let v = 0; v < len; v += 2) {
            const vx = hitVertsBuf[v], vy = hitVertsBuf[v + 1];
            if (vx < minX) minX = vx; if (vx > maxX) maxX = vx;
            if (vy < minY) minY = vy; if (vy > maxY) maxY = vy;
          }
          if (wx < minX - pad || wx > maxX + pad || wy < minY - pad || wy > maxY + pad) continue;
          const tris = att.triangles;
          if (tris && tris.length >= 3) {
            for (let t = 0; t < tris.length; t += 3) {
              const i0 = tris[t] * 2, i1 = tris[t + 1] * 2, i2 = tris[t + 2] * 2;
              if (pointInTri(wx, wy, hitVertsBuf[i0], hitVertsBuf[i0 + 1], hitVertsBuf[i1], hitVertsBuf[i1 + 1], hitVertsBuf[i2], hitVertsBuf[i2 + 1])) {
                return true;
              }
            }
          } else {
            return true;
          }
        } else if (sp.RegionAttachment && att instanceof sp.RegionAttachment) {
          att.computeWorldVertices(s, hitVertsBuf, 0, 2);
          if (pointInTri(wx, wy, hitVertsBuf[0], hitVertsBuf[1], hitVertsBuf[2], hitVertsBuf[3], hitVertsBuf[4], hitVertsBuf[5]) ||
              pointInTri(wx, wy, hitVertsBuf[0], hitVertsBuf[1], hitVertsBuf[4], hitVertsBuf[5], hitVertsBuf[6], hitVertsBuf[7])) {
            return true;
          }
        }
      }
      return false;
    }

    function projectClassroom(cw, ch, dt) {
      const stCfg = getDevCfg().stage;
      if (stageCenterAnim) {
        const p = Math.min(1, (performance.now() - stageCenterAnim.start) / stageCenterAnim.duration);
        camAnchorX = stageCenterAnim.from + (stageCenterAnim.to - stageCenterAnim.from) * easeOutCubicBezier(p);
        if (p >= 1) stageCenterAnim = null;
      } else {
        const targetAnchor = getStageCenterNorm();
        camAnchorX = dt > 0 ? camAnchorX + (targetAnchor - camAnchorX) * Math.min(1, dt * 10) : targetAnchor;
      }

      const b = CLASSROOM_STAGE_BOUNDS;
      const baseScale = Math.max(cw / b.w, ch / b.h);
      const zoom = Math.max(1.0, stCfg.zoom || 1);
      const scale = baseScale * zoom;
      const viewW = cw / scale;
      const viewH = ch / scale;

      const minCamX = b.x;
      const maxCamX = Math.max(b.x, b.x + b.w - viewW);
      const defaultCamX = b.x + (b.w - viewW) * 0.42;
      const camX = Math.max(minCamX, Math.min(maxCamX, defaultCamX - (stCfg.offsetX || 0)));

      const minCamY = b.y;
      const maxCamY = Math.max(b.y, b.y + b.h - viewH);
      const defaultCamY = b.y + (b.h - viewH) * 0.46;
      const camY = Math.max(minCamY, Math.min(maxCamY, defaultCamY - (stCfg.offsetY || 0)));

      mvp.ortho2d(camX, camY, viewW, viewH);
      if (!lastRoomCam) lastRoomCam = { camX, camY, viewW, viewH };
      else { lastRoomCam.camX = camX; lastRoomCam.camY = camY; lastRoomCam.viewW = viewW; lastRoomCam.viewH = viewH; }
      return lastRoomCam;
    }

    function projectCloseUp(cw, ch) {
      const cCfg = getDevCfg().closeup;
      const userScale = Math.max(0.5, cCfg.scale || 1.0);
      const visibleH = (closeBounds.h * 0.72) / userScale;
      const viewH = visibleH;
      const viewW = viewH * (cw / ch);
      const charCx = closeBounds.x + closeBounds.w * 0.5;
      const topY = closeBounds.y + closeBounds.h + closeBounds.h * 0.10;
      const camX = charCx - viewW * camAnchorX - (cCfg.offsetX || 0) * 1.6;
      const camY = (topY - viewH) - (cCfg.offsetY || 0) * 1.6;
      closeMvp.ortho2d(camX, camY, viewW, viewH);

      const wx0 = closeBounds.x + closeBounds.w * 0.14;
      const wx1 = closeBounds.x + closeBounds.w * 0.86;
      const wy0 = camY;
      const wy1 = closeBounds.y + closeBounds.h;
      const x0 = ((wx0 - camX) / viewW) * window.innerWidth;
      const x1 = ((wx1 - camX) / viewW) * window.innerWidth;
      const yTop = (1 - (wy1 - camY) / viewH) * window.innerHeight;
      const yBot = (1 - (wy0 - camY) / viewH) * window.innerHeight;
      const prevR = closeScreenRect;
      closeScreenRect = { x0, x1, y0: Math.max(0, yTop), y1: Math.min(window.innerHeight, yBot) };
      if (getDevCfg().hitboxes.show) updateHitboxOverlay();
      if (!prevR || Math.abs(prevR.x0 - x0) > 1 || Math.abs(prevR.x1 - x1) > 1 || Math.abs(prevR.y0 - closeScreenRect.y0) > 1 || Math.abs(prevR.y1 - closeScreenRect.y1) > 1) {
        applyBubbleConfig();
      }
      return { camX, camY, viewW, viewH };
    }
)HTML";

  html += R"HTML(    function createHoloCompPipeline() {
      if (!gl) return null;
      const vsSrc = `
attribute vec2 a_pos;
varying vec2 v_uv;
void main() {
  v_uv = a_pos * 0.5 + 0.5;
  gl_Position = vec4(a_pos, 0.0, 1.0);
}`;
      const fsSrc = `
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
uniform vec2 u_yRange;
uniform vec3 u_color;
uniform float u_mix;
uniform float u_glow;
uniform float u_alpha;
void main() {
  vec4 c = texture2D(u_tex, v_uv);
  if (c.a <= 0.003) discard;
  vec3 srcRgb = clamp(c.rgb / c.a, 0.0, 1.0);
  float gradT = clamp((v_uv.y - u_yRange.x) / max(u_yRange.y - u_yRange.x, 0.01), 0.0, 1.0);
  float gCurve = smoothstep(0.12, 0.92, gradT);
  vec3 botCol = clamp(u_color * vec3(0.88, 0.78, 1.04), 0.0, 1.0);
  vec3 topCol = mix(u_color, vec3(1.0), 0.44);
  vec3 gradCol = mix(botCol, topCol, gCurve);
  float luma = dot(srcRgb, vec3(0.299, 0.587, 0.114));
  vec3 holoBody = clamp(gradCol * (0.76 + 0.24 * luma + 0.18 * u_glow) + srcRgb * 0.22, 0.0, 1.0);
  float hiMask = smoothstep(0.58, 0.96, luma);
  vec3 overlayRgb = mix(holoBody, vec3(1.0), clamp(hiMask * 0.34 + gCurve * 0.36, 0.0, 0.78));
  vec3 outRgb = mix(srcRgb, overlayRgb, u_mix);
  gl_FragColor = vec4(outRgb * (c.a * u_alpha), c.a * u_alpha);
}`;
      const compile = (type, src) => {
        const sh = gl.createShader(type);
        gl.shaderSource(sh, src);
        gl.compileShader(sh);
        if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) { gl.deleteShader(sh); return null; }
        return sh;
      };
      const vs = compile(gl.VERTEX_SHADER, vsSrc);
      const fs = compile(gl.FRAGMENT_SHADER, fsSrc);
      if (!vs || !fs) return null;
      const prog = gl.createProgram();
      gl.attachShader(prog, vs);
      gl.attachShader(prog, fs);
      gl.linkProgram(prog);
      gl.deleteShader(vs);
      gl.deleteShader(fs);
      if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) { gl.deleteProgram(prog); return null; }
      const vbo = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1]), gl.STATIC_DRAW);
      gl.bindBuffer(gl.ARRAY_BUFFER, null);
      return {
        prog, vbo,
        aPos: gl.getAttribLocation(prog, "a_pos"),
        uTex: gl.getUniformLocation(prog, "u_tex"),
        uYRange: gl.getUniformLocation(prog, "u_yRange"),
        uColor: gl.getUniformLocation(prog, "u_color"),
        uMix: gl.getUniformLocation(prog, "u_mix"),
        uGlow: gl.getUniformLocation(prog, "u_glow"),
        uAlpha: gl.getUniformLocation(prog, "u_alpha"),
      };
    }

    function ensureHoloFbo(w, h) {
      if (!gl || w < 2 || h < 2) return null;
      if (holoFbo && holoFbo.w === w && holoFbo.h === h) return holoFbo;
      if (holoFbo) {
        try { gl.deleteFramebuffer(holoFbo.fbo); gl.deleteTexture(holoFbo.tex); } catch (_) {}
        holoFbo = null;
      }
      const tex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, tex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      const fbo = gl.createFramebuffer();
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
      const ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.bindTexture(gl.TEXTURE_2D, null);
      if (!ok) {
        try { gl.deleteFramebuffer(fbo); gl.deleteTexture(tex); } catch (_) {}
        return null;
      }
      holoFbo = { fbo, tex, w, h };
      return holoFbo;
    }

    const HOLO_TRI_CORNER_RADIUS = 0.04; // 0 = sharp, 0.04 = subtle rounded (matches SHARD_CORNER_RADIUS), max 0.35
    function createHoloTriPipeline() {
      if (!gl) return null;
      const vsSrc = `
attribute vec2 a_pos;
attribute vec2 a_local;
attribute float a_alpha;
attribute float a_shade;
uniform mat4 u_mvp;
varying vec2 v_local;
varying float v_alpha;
varying float v_shade;
void main() {
  v_local = a_local;
  v_alpha = a_alpha;
  v_shade = a_shade;
  gl_Position = u_mvp * vec4(a_pos, 0.0, 1.0);
}`;
      const fsSrc = `
precision mediump float;
varying vec2 v_local;
varying float v_alpha;
varying float v_shade;
uniform vec3 u_color;
uniform vec3 u_color2;
uniform float u_pass;
float sdBaTriangle(vec2 p) {
  vec2 v0 = vec2(-0.8660254, -0.5);
  vec2 v1 = vec2( 0.8660254, -0.5);
  vec2 v2 = vec2( 0.0,        1.0);
  vec2 e0 = v1 - v0, e1 = v2 - v1, e2 = v0 - v2;
  vec2 o0 = p - v0,  o1 = p - v1,  o2 = p - v2;
  vec2 n0 = o0 - e0 * clamp(dot(o0, e0) / dot(e0, e0), 0.0, 1.0);
  vec2 n1 = o1 - e1 * clamp(dot(o1, e1) / dot(e1, e1), 0.0, 1.0);
  vec2 n2 = o2 - e2 * clamp(dot(o2, e2) / dot(e2, e2), 0.0, 1.0);
  float d2 = min(dot(n0, n0), min(dot(n1, n1), dot(n2, n2)));
  bool inside = (e0.x * o0.y - e0.y * o0.x >= 0.0)
             && (e1.x * o1.y - e1.y * o1.x >= 0.0)
             && (e2.x * o2.y - e2.y * o2.x >= 0.0);
  return sqrt(d2) * (inside ? -1.0 : 1.0);
}
float sdBaTriangleRounded(vec2 p, float r) {
  float cr = clamp(r, 0.0, 0.42);
  if (cr <= 0.0001) return sdBaTriangle(p);
  float s = max(0.08, 1.0 - cr * 2.0);
  return sdBaTriangle(p / s) * s - cr;
}
void main() {
  float d = sdBaTriangleRounded(v_local, ${Math.max(0, Math.min(0.42, HOLO_TRI_CORNER_RADIUS)).toFixed(4)});
  vec3 baseCol = mix(u_color, u_color2, clamp(v_shade * 0.72, 0.0, 1.0));
  if (u_pass < 0.5) {
    float halo = exp(-max(d, 0.0) * 2.15) * 0.82;
    if (halo <= 0.006) discard;
    gl_FragColor = vec4(mix(baseCol, vec3(1.0), 0.45 * halo), halo * v_alpha * 0.65);
    return;
  }
  float cov = 1.0 - smoothstep(-0.018, 0.018, d);
  if (cov <= 0.004) discard;
  float grad = clamp(0.48 + v_local.y * 0.42 + v_local.x * 0.22, 0.0, 1.0);
  float rim = smoothstep(-0.11, -0.004, d) * 0.44;
  vec3 col = mix(baseCol, vec3(1.0), clamp(0.18 + grad * 0.48 + v_shade * 0.24 + rim, 0.0, 0.96));
  float glassAlpha = cov * v_alpha * (0.58 + grad * 0.36 + rim * 0.25);
  gl_FragColor = vec4(col, clamp(glassAlpha, 0.0, 0.96));
}`;
      const compile = (type, src) => {
        const sh = gl.createShader(type);
        gl.shaderSource(sh, src);
        gl.compileShader(sh);
        if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) { gl.deleteShader(sh); return null; }
        return sh;
      };
      const vs = compile(gl.VERTEX_SHADER, vsSrc);
      const fs = compile(gl.FRAGMENT_SHADER, fsSrc);
      if (!vs || !fs) return null;
      const prog = gl.createProgram();
      gl.attachShader(prog, vs);
      gl.attachShader(prog, fs);
      gl.linkProgram(prog);
      gl.deleteShader(vs);
      gl.deleteShader(fs);
      if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) { gl.deleteProgram(prog); return null; }
      return {
        prog,
        vbo: gl.createBuffer(),
        aPos: gl.getAttribLocation(prog, "a_pos"),
        aLocal: gl.getAttribLocation(prog, "a_local"),
        aAlpha: gl.getAttribLocation(prog, "a_alpha"),
        aShade: gl.getAttribLocation(prog, "a_shade"),
        uMvp: gl.getUniformLocation(prog, "u_mvp"),
        uColor: gl.getUniformLocation(prog, "u_color"),
        uColor2: gl.getUniformLocation(prog, "u_color2"),
        uPass: gl.getUniformLocation(prog, "u_pass"),
        buf: new Float32Array(40 * 6 * 6),
      };
    }
)HTML";

  html += R"HTML(    function triHash(n) {
      const x = Math.sin(n * 127.1 + 311.7) * 43758.5453123;
      return x - Math.floor(x);
    }

    function extractCharBounds(skel) {
      const sp = window.spine;
      if (!sp || !skel) return null;
      let minX = Infinity, maxX = -Infinity, minY = Infinity, maxY = -Infinity;
      for (let i = 0; i < skel.slots.length; i++) {
        const slot = skel.slots[i];
        if (slot.color.a <= 0.05) continue;
        const att = slot.getAttachment();
        if (!att) continue;
        let count = 0;
        if (att instanceof sp.RegionAttachment) {
          att.computeWorldVertices(slot, holoScratchVerts, 0, 2);
          count = 8;
        } else if (att instanceof sp.MeshAttachment) {
          const len = att.hullLength > 0 ? att.hullLength : att.worldVerticesLength;
          if (len > holoScratchVerts.length) holoScratchVerts = new Float32Array(len + 64);
          att.computeWorldVertices(slot, 0, len, holoScratchVerts, 0, 2);
          count = len;
        }
        const step = count > 32 ? 4 : 2;
        for (let k = 0; k < count; k += step) {
          const wx = holoScratchVerts[k];
          const wy = holoScratchVerts[k + 1];
          if (!Number.isFinite(wx) || !Number.isFinite(wy)) continue;
          if (wx < minX) minX = wx;
          if (wx > maxX) maxX = wx;
          if (wy < minY) minY = wy;
          if (wy > maxY) maxY = wy;
        }
      }
      if (!Number.isFinite(minX) || maxY <= minY + 1) return null;
      return { cx: (minX + maxX) * 0.5, cy: (minY + maxY) * 0.5, w: Math.max(40, maxX - minX), h: maxY - minY };
    }

    function drawHoloTriangles(charBox, mvpMat, col, effGlow, mixAmt, alphaAmt, userGlow, layer) {
      if (!holoTri || !gl || !charBox) return;
      if (effGlow <= 0.01 || alphaAmt <= 0.015) return;
      const totalMs = Math.max(400, Number(getDevCfg().stage.holoDurationMs) || 1000);
      const phaseMs = closeMode === "demat" ? Math.max(120, totalMs * 0.28) : Math.max(380, totalMs * 0.96);
      const phaseP = Math.max(0, Math.min(1, ((holoClock - holoPhaseClockStart) * 1000) / phaseMs));
      const seed = Math.floor(holoPhaseStart) * 0.0173 + layer * 97.1;
      const sizeScale = Math.min(1.45, 0.65 + userGlow * 0.35);
      const QUADS = [[-1, 1], [1, 1], [-1, -1], [1, -1]];
      const count = layer === 0 ? 4 : 8;
      const heroIdx = Math.floor(triHash(seed + 0.7) * 4) % 4;

      const buf = holoTri.buf;
      let ptr = 0;
      let drawn = 0;
      const QUAD = [[-2.4, -2.4], [2.4, -2.4], [2.4, 2.4], [-2.4, -2.4], [2.4, 2.4], [-2.4, 2.4]];
      const spanX = Math.max(charBox.w, charBox.h * 0.58);
      const spanY = charBox.h;

      for (let i = 0; i < count; i++) {
        const s = seed + i * 31.7;
        const q = QUADS[i % 4];
        const qx = q[0], qy = q[1];
        const startT = layer === 0 ? (0.04 + triHash(s + 1.1) * 0.16) : (0.10 + triHash(s + 1.1) * 0.24);
        const rawLifeT = layer === 0 ? (0.62 + triHash(s + 2.3) * 0.22) : (0.54 + triHash(s + 2.3) * 0.24);
        const lifeT = Math.max(0.15, Math.min(rawLifeT, 0.98 - startT));
        const u = (phaseP - startT) / lifeT;
        if (u <= 0.001 || u >= 0.999) continue;

        const scaleEnv = Math.pow(Math.sin(u * Math.PI), 0.70);
        const nx = qx * (layer === 0 ? (0.05 + triHash(s + 3.7) * 0.22) : (0.08 + triHash(s + 3.7) * 0.28));
        const ny = qy * (layer === 0 ? (0.05 + triHash(s + 5.3) * 0.22) : (0.05 + triHash(s + 5.3) * 0.28));
        const vx = qx * (layer === 0 ? (0.01 + triHash(s + 7.1) * 0.03) : (0.02 + triHash(s + 7.1) * 0.06));
        const vy = layer === 0 ? (0.02 + triHash(s + 9.7) * 0.03) : (0.07 + triHash(s + 9.7) * 0.09);
        const dir = triHash(s + 11.3) > 0.5 ? 1 : -1;

        const baseR = layer === 0
          ? (0.052 + triHash(s + 13.9) * 0.042)
          : (0.012 + triHash(s + 13.9) * 0.013);
        const radius = spanY * baseR * sizeScale * scaleEnv;
        if (radius <= 0.5) continue;

        const cx = charBox.cx + (nx + vx * u) * spanX;
        const cy = charBox.cy + (ny + vy * u) * spanY;
        const isHero = layer === 0 && i === heroIdx;
        const baseAlpha = layer === 0
          ? (isHero ? 0.84 : (0.42 + triHash(s + 17.3) * 0.24))
          : (0.86 + triHash(s + 17.3) * 0.12);
        const triAlpha = Math.min(0.96, baseAlpha * scaleEnv * Math.min(1.25, effGlow) * alphaAmt);
        if (triAlpha <= 0.02) continue;
        const shade = layer === 0
          ? (isHero ? 0.85 : (0.18 + triHash(s + 19.1) * 0.45))
          : (0.45 + triHash(s + 19.1) * 0.55);

        for (let v = 0; v < 6; v++) {
          const lx = QUAD[v][0], ly = QUAD[v][1];
          buf[ptr++] = cx + lx * radius;
          buf[ptr++] = cy + ly * dir * radius;
          buf[ptr++] = lx;
          buf[ptr++] = ly;
          buf[ptr++] = triAlpha;
          buf[ptr++] = shade;
        }
        drawn++;
      }
      if (drawn === 0) return;

      const isPink = col[0] > col[2];
      const col2 = isPink ? [0.76, 0.74, 1.0] : [0.72, 0.93, 1.0];

      gl.useProgram(holoTri.prog);
      gl.uniformMatrix4fv(holoTri.uMvp, false, mvpMat.values);
      gl.uniform3f(holoTri.uColor, col[0], col[1], col[2]);
      gl.uniform3f(holoTri.uColor2, col2[0], col2[1], col2[2]);
      gl.bindBuffer(gl.ARRAY_BUFFER, holoTri.vbo);
      gl.bufferData(gl.ARRAY_BUFFER, buf.subarray(0, ptr), gl.DYNAMIC_DRAW);
      const stride = 6 * 4;
      gl.enableVertexAttribArray(holoTri.aPos);
      gl.vertexAttribPointer(holoTri.aPos, 2, gl.FLOAT, false, stride, 0);
      gl.enableVertexAttribArray(holoTri.aLocal);
      gl.vertexAttribPointer(holoTri.aLocal, 2, gl.FLOAT, false, stride, 8);
      gl.enableVertexAttribArray(holoTri.aAlpha);
      gl.vertexAttribPointer(holoTri.aAlpha, 1, gl.FLOAT, false, stride, 16);
      gl.enableVertexAttribArray(holoTri.aShade);
      gl.vertexAttribPointer(holoTri.aShade, 1, gl.FLOAT, false, stride, 20);
      gl.enable(gl.BLEND);
      // Pass 0: Luminous colored bloom halo
      gl.uniform1f(holoTri.uPass, 0.0);
      gl.blendFunc(gl.SRC_ALPHA, gl.ONE);
      gl.drawArrays(gl.TRIANGLES, 0, drawn * 6);
      // Pass 1: Crisp 60-deg frosted glass triangle with additive prism overlap
      gl.uniform1f(holoTri.uPass, 1.0);
      gl.blendFunc(gl.SRC_ALPHA, gl.ONE);
      gl.drawArrays(gl.TRIANGLES, 0, drawn * 6);
      gl.disableVertexAttribArray(holoTri.aPos);
      gl.disableVertexAttribArray(holoTri.aLocal);
      gl.disableVertexAttribArray(holoTri.aAlpha);
      gl.disableVertexAttribArray(holoTri.aShade);
      gl.bindBuffer(gl.ARRAY_BUFFER, null);
      gl.useProgram(null);
    }
)HTML";

  html += R"HTML(    function drawSkeletonWithHolo(skel, pma, cam, mixAmt, glowAmt, alphaAmt, colorOverride = null, opts = null) {
      const tCfg = SHITTIM_THEMES[state.theme] || SHITTIM_THEMES.arona;
      const col = colorOverride || tCfg.holoColor || [0.18, 0.84, 1.0];
      const userGlow = Math.max(0, Number(getDevCfg().stage.holoGlow ?? 1.0));
      const effGlow = glowAmt * userGlow;
      const activeMvp = skel === closeSkeleton ? closeMvp : mvp;
      const fbo = (holoComp && (mixAmt > 0.005 || effGlow > 0.005) && canvas) ? ensureHoloFbo(canvas.width, canvas.height) : null;

      if (!fbo) {
        shader.bind();
        shader.setUniformi(window.spine.Shader.SAMPLER, 0);
        shader.setUniform4x4f(window.spine.Shader.MVP_MATRIX, activeMvp.values);
        batcher.begin(shader);
        renderer.premultipliedAlpha = pma;
        renderer.draw(batcher, skel);
        batcher.end();
        shader.unbind();
        return;
      }

      const charBox = (opts && opts.charBox !== undefined)
        ? opts.charBox
        : ((effGlow > 0.01 && alphaAmt > 0.01) ? extractCharBounds(skel) : null);
      if (charBox && !(opts && opts.skipBackTri)) {
        drawHoloTriangles(charBox, activeMvp, col, effGlow, mixAmt, alphaAmt, userGlow, 0);
      }

      // Step 1: Render the untouched Spine character normally into offscreen transparent FBO
      const prevColorA = skel.color.a;
      skel.color.a = 1.0;
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo.fbo);
      gl.viewport(0, 0, fbo.w, fbo.h);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      shader.bind();
      shader.setUniformi(window.spine.Shader.SAMPLER, 0);
      shader.setUniform4x4f(window.spine.Shader.MVP_MATRIX, activeMvp.values);
      batcher.begin(shader);
      renderer.premultipliedAlpha = pma;
      renderer.draw(batcher, skel);
      batcher.end();
      shader.unbind();
      skel.color.a = prevColorA;
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, fbo.w, fbo.h);

      // Step 2: Composite unified character texture onto canvas with screen-space luminous overlay
      gl.useProgram(holoComp.prog);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, fbo.tex);
      const yMinUv = charBox ? Math.max(0, Math.min(1, ((charBox.cy - charBox.h * 0.5) - cam.camY) / Math.max(1, cam.viewH))) : 0.0;
      const yMaxUv = charBox ? Math.max(yMinUv + 0.05, Math.min(1, ((charBox.cy + charBox.h * 0.5) - cam.camY) / Math.max(1, cam.viewH))) : 1.0;
      gl.uniform1i(holoComp.uTex, 0);
      gl.uniform2f(holoComp.uYRange, yMinUv, yMaxUv);
      gl.uniform3f(holoComp.uColor, col[0], col[1], col[2]);
      gl.uniform1f(holoComp.uMix, Math.max(0, Math.min(1, mixAmt)));
      gl.uniform1f(holoComp.uGlow, Math.max(0, Math.min(1.4, effGlow)));
      gl.uniform1f(holoComp.uAlpha, Math.max(0, Math.min(1, alphaAmt)));
      gl.bindBuffer(gl.ARRAY_BUFFER, holoComp.vbo);
      gl.enableVertexAttribArray(holoComp.aPos);
      gl.vertexAttribPointer(holoComp.aPos, 2, gl.FLOAT, false, 0, 0);
      gl.enable(gl.BLEND);
      gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      gl.drawArrays(gl.TRIANGLES, 0, 6);
      gl.disableVertexAttribArray(holoComp.aPos);
      gl.bindBuffer(gl.ARRAY_BUFFER, null);
      gl.bindTexture(gl.TEXTURE_2D, null);
      gl.useProgram(null);

      if (charBox && !(opts && opts.skipFrontTri)) {
        drawHoloTriangles(charBox, activeMvp, col, effGlow, mixAmt, alphaAmt, userGlow, 1);
      }
    }

    function applyCloseCursorFollow(dt) {
      if (!closeSkeleton || !tmpVec || (closeMode !== "active" && closeMode !== "mat")) return;
      const cCfg = getDevCfg().closeup;
      const eyeStr = Math.max(0, Math.min(1.5, Number(cCfg.eyeStrength ?? 0.85)));
      const patStr = Math.max(0, Math.min(1.5, Number(cCfg.patStrength ?? 0.85)));

      // Strict separation: Look -> Touch_Eye only; Pat -> Touch_Point only
      const eyeTx = looking ? pointerNormX * eyeStr : 0;
      const eyeTy = looking ? pointerNormY * eyeStr : 0;
      const patTx = patting ? pointerNormX * patStr : 0;
      const patTy = patting ? pointerNormY * patStr : 0;
      const kEye = dt > 0 ? Math.min(1, dt * (looking ? 12 : 8)) : 1;
      const kPat = dt > 0 ? Math.min(1, dt * (patting ? 12 : 8)) : 1;
      eyeLerpX += (eyeTx - eyeLerpX) * kEye;
      eyeLerpY += (eyeTy - eyeLerpY) * kEye;
      patLerpX += (patTx - patLerpX) * kPat;
      patLerpY += (patTy - patLerpY) * kPat;

      const unit = (closeBounds.h || 2000) * 0.01;
      const applyBoneWorldOffset = (bone, lx, ly, multX, multY, capX, capY) => {
        if (!bone || !bone.parent) return;
        if (Math.abs(lx) < 0.0005 && Math.abs(ly) < 0.0005) return;
        const dxW = Math.max(-capX, Math.min(capX, lx * unit * multX));
        const dyW = Math.max(-capY, Math.min(capY, ly * unit * multY));
        tmpVec.set(bone.worldX + dxW, bone.worldY + dyW);
        bone.parent.worldToLocal(tmpVec);
        bone.x = tmpVec.x;
        bone.y = tmpVec.y;
      };
      applyBoneWorldOffset(touchEyeBone, eyeLerpX, eyeLerpY, 1.1, 0.8, unit * 1.4, unit * 1.0);
      applyBoneWorldOffset(touchPointBone, patLerpX, patLerpY, 0.9, 0.65, unit * 1.2, unit * 0.85);
    }

    let holoPhaseClockStart = 0;

    function releaseHoloFbo() {
      if (gl && holoFbo) {
        try { gl.deleteFramebuffer(holoFbo.fbo); gl.deleteTexture(holoFbo.tex); } catch (_) {}
      }
      holoFbo = null;
    }

    function updateHologramState() {
      const totalMs = Math.max(400, Number(getDevCfg().stage.holoDurationMs) || 1000);
      const dematMs = Math.max(120, totalMs * 0.28);
      const matMs = Math.max(380, totalMs * 0.96);
      const holdMs = Math.max(90, totalMs * 0.213);
      const overlayEndMs = Math.max(holdMs + 90, totalMs * 0.415);
      const b = el("speechBubble");
      const elapsed = Math.max(0, (holoClock - holoPhaseClockStart) * 1000);

      if (closeMode === "demat") {
        const p = Math.min(1, elapsed / dematMs);
        seatedHoloMix = Math.min(1, p * 2.4);
        seatedHoloGlow = Math.sin(Math.min(1, p) * Math.PI);
        seatedAlpha = p < 0.42 ? 1.0 : Math.max(0, 1 - (p - 0.42) / 0.58);
        if (b) b.style.opacity = String(Math.max(0, 1 - p * 1.8));
      } else if (closeMode === "mat") {
        const p = Math.min(1, elapsed / matMs);
        if (elapsed < holdMs) {
          const hp = elapsed / holdMs;
          closeAlpha = Math.min(1, hp * 2.2);
          holoMix = 1.0;
          holoGlowAmt = 0.45 + 0.55 * Math.sin(Math.min(1, hp) * Math.PI * 0.85);
          if (b) b.style.opacity = "0";
        } else {
          const ovDp = Math.min(1, (elapsed - holdMs) / (overlayEndMs - holdMs));
          const ovEase = 1 - Math.pow(1 - ovDp, 2);
          const triDp = Math.min(1, (elapsed - holdMs) / Math.max(1, matMs - holdMs));
          const triFade = Math.pow(triDp, 1.45);
          closeAlpha = 1.0;
          holoMix = Math.max(0, 1 - ovEase);
          holoGlowAmt = Math.max(0, 1 - triFade);
          if (b) b.style.opacity = String(ovEase);
        }
        if (p >= 1) {
          closeMode = "active";
          closeAlpha = 1;
          holoMix = 0;
          holoGlowAmt = 0;
          releaseHoloFbo();
          if (b) b.style.opacity = "";
          updateStageHint();
          onStateChanged();
        }
      }
    }

    function renderFrame(dt) {
      if (!gl || !skeleton || !animState) return;
)HTML";

  html += R"HTML(      const dim = resizeCanvas();
      if (!dim) return;
      holoClock += dt;
      const animDt = dt * Math.max(0.1, Number(getDevCfg().stage.timeScale || 1.0));

      const roomCam = projectClassroom(dim.cw, dim.ch, dt);
      animState.update(animDt);
      animState.apply(skeleton);
      skeleton.update(animDt);
      skeleton.updateWorldTransform(window.spine.Physics.update);

      if (closeMode === "demat" || closeMode === "mat") {
        updateHologramState();
      } else if (closeMode === "exiting") {
        closeAlpha = Math.max(0, closeAlpha - (dt > 0 ? dt * 3.8 : 1));
        if (closeAlpha <= 0) {
          closeMode = "idle";
          closeScreenRect = null;
          seatedHoloMix = 0;
          seatedHoloGlow = 0;
          seatedAlpha = 1;
          releaseHoloFbo();
          updateStageHint();
          updateHitboxOverlay();
          scheduleClassroomIdleVoices();
          onStateChanged();
        }
      }

      if (state.theme === "plana") gl.clearColor(0.051, 0.039, 0.086, 1);
      else gl.clearColor(0.831, 0.918, 1.0, 1);
      gl.clear(gl.COLOR_BUFFER_BIT);

      const hideSeated = bgSlotNames.size > 0 && (
        closeMode === "demat" || closeMode === "mat" || closeMode === "active" || seatedAlpha <= 0.01
      );
      if (hideSeated) {
        // Preserve exact Spine drawOrder so foreground desks/pot stay IN FRONT of characters during demat
        const saved = skeleton.slots.map((s) => s.color.a);
        const drawOrd = skeleton.drawOrder || skeleton.slots;
        const isDemat = closeMode === "demat" && seatedAlpha > 0.01;
        if (isDemat) {
          // Exact Spine drawOrder run-splitting: preserves interleaved occlusion (desks between legs & arms, walls in front of peeking Arona, etc.)
          const isNighttimeAronaSlot = (nm) => {
            if (!nm) return false;
            if (nm.startsWith("G_01_") || nm.startsWith("E_00_")) return true;
            if (nm.startsWith("F_01")) {
              if (nm.startsWith("F_01_00_") || nm === "F_01_L_Hand" || nm === "F_01B_L_Hand" || nm === "F_01_Light_00") return false;
              return true;
            }
            if (nm.startsWith("F_00")) {
              if (nm === "F_00_0_LIGHT_01") return true;
              if (nm.startsWith("F_00_0_") || nm === "F_00Hand") return false;
              return true;
            }
            return false;
          };
          const compCol = (companionSlotNames.size > 0 && companionProfile && companionProfile.holoColor) ? companionProfile.holoColor : null;
          const altCol = compCol || (state.theme === "plana" ? SHITTIM_THEMES.arona.holoColor : null);
          const slotIdxMap = new Map();
          for (let i = 0; i < skeleton.slots.length; i++) slotIdxMap.set(skeleton.slots[i], i);

          const slotGroup = new Uint8Array(skeleton.slots.length);
          let hasGroup2 = false;
          for (let i = 0; i < skeleton.slots.length; i++) {
            const nm = skeleton.slots[i].data.name;
            if (bgSlotNames.has(nm)) {
              slotGroup[i] = 0;
            } else if (compCol && companionSlotNames.has(nm)) {
              slotGroup[i] = 2;
              if (saved[i] > 0.01 && skeleton.slots[i].getAttachment()) hasGroup2 = true;
            } else if (!compCol && state.theme === "plana" && isNighttimeAronaSlot(nm)) {
              slotGroup[i] = 2;
              if (saved[i] > 0.01 && skeleton.slots[i].getAttachment()) hasGroup2 = true;
            } else {
              slotGroup[i] = 1;
            }
          }

          // Compute unified bounding boxes per character group so vertical gradient & triangles span the full character seamlessly
          const computeGroupBox = (grp) => {
            for (let i = 0; i < skeleton.slots.length; i++) {
              skeleton.slots[i].color.a = slotGroup[i] === grp ? saved[i] : 0;
            }
            return extractCharBounds(skeleton);
          };
          const box1 = computeGroupBox(1);
          const box2 = hasGroup2 ? computeGroupBox(2) : null;

          // Group contiguous visible slots in exact Spine drawOrder
          const runs = [];
          const firstRun = { 1: -1, 2: -1 };
          const lastRun = { 1: -1, 2: -1 };
          for (let oi = 0; oi < drawOrd.length; oi++) {
            const sl = drawOrd[oi];
            const idx = slotIdxMap.get(sl);
            if (idx === undefined || saved[idx] <= 0.01 || !sl.getAttachment()) continue;
            const grp = slotGroup[idx];
            if (!runs.length || runs[runs.length - 1].group !== grp) {
              runs.push({ group: grp, indices: [idx] });
            } else {
              runs[runs.length - 1].indices.push(idx);
            }
            const rIdx = runs.length - 1;
            if (grp === 1 || grp === 2) {
              if (firstRun[grp] < 0) firstRun[grp] = rIdx;
              lastRun[grp] = rIdx;
            }
          }

          for (let rIdx = 0; rIdx < runs.length; rIdx++) {
            const run = runs[rIdx];
            for (let i = 0; i < skeleton.slots.length; i++) skeleton.slots[i].color.a = 0;
            for (const idx of run.indices) skeleton.slots[idx].color.a = saved[idx];
            if (run.group === 0) {
              drawSkeletonWithHolo(skeleton, isPma, roomCam, 0, 0, 1);
            } else if (run.group === 1) {
              drawSkeletonWithHolo(skeleton, isPma, roomCam, seatedHoloMix, seatedHoloGlow, seatedAlpha, null, {
                charBox: box1,
                skipBackTri: rIdx !== firstRun[1],
                skipFrontTri: rIdx !== lastRun[1],
              });
            } else {
              drawSkeletonWithHolo(skeleton, isPma, roomCam, seatedHoloMix, seatedHoloGlow, seatedAlpha, altCol, {
                charBox: box2,
                skipBackTri: rIdx !== firstRun[2],
                skipFrontTri: rIdx !== lastRun[2],
              });
            }
          }
        } else {
          for (let i = 0; i < skeleton.slots.length; i++) {
            if (!bgSlotNames.has(skeleton.slots[i].data.name)) skeleton.slots[i].color.a = 0;
          }
          drawSkeletonWithHolo(skeleton, isPma, roomCam, 0, 0, 1);
        }
        for (let i = 0; i < skeleton.slots.length; i++) skeleton.slots[i].color.a = saved[i];
      } else {
        drawSkeletonWithHolo(skeleton, isPma, roomCam, 0, 0, 1);
      }

      if (closeSkeleton && closeAnimState && closeAlpha > 0.01) {
        const sprCam = projectCloseUp(dim.cw, dim.ch);
        if (touchEyeBone) { touchEyeBone.x = touchEyeBone.data.x; touchEyeBone.y = touchEyeBone.data.y; }
        if (touchPointBone) { touchPointBone.x = touchPointBone.data.x; touchPointBone.y = touchPointBone.data.y; }
        closeAnimState.update(animDt);
        closeAnimState.apply(closeSkeleton);
        let savedMouth = null;
        if (lipSyncData && lipSyncData.allMouthSlots.length) {
          savedMouth = lipSyncData.allMouthSlots.map((idx) => {
            const sl = closeSkeleton.slots[idx];
            return { idx, att: sl ? sl.getAttachment() : null, a: sl ? sl.color.a : 1 };
          });
        }
        const lipCrossFade = applyCloseLipSync(dt);
        closeSkeleton.update(animDt);
        closeSkeleton.updateWorldTransform(window.spine.Physics.none);
        applyCloseCursorFollow(dt);
        closeSkeleton.updateWorldTransform(window.spine.Physics.update);
        closeSkeleton.color.a = closeAlpha;
        drawSkeletonWithHolo(closeSkeleton, closeIsPma, sprCam, holoMix, holoGlowAmt, closeAlpha);
        if (lipCrossFade && holoMix < 0.05) {
          drawLipCrossFadeOverlay(lipCrossFade, sprCam);
        }
        if (savedMouth) {
          for (const m of savedMouth) {
            const sl = closeSkeleton.slots[m.idx];
            if (sl) {
              sl.setAttachment(m.att);
              sl.color.a = m.a;
            }
          }
        }
      }
    }

)HTML";

  html += R"HTML(    let lipSyncData = null;
    let lipFast = 0;
    let lipSlow = 0;
    let lipOpen = 0;
    let lipMorph = 0;
    let lipActiveBlend = 0;

    function initCloseUpLipSync(skel, themeName) {
      lipSyncData = null;
      lipFast = 0;
      lipSlow = 0;
      lipOpen = 0;
      lipMorph = 0;
      lipActiveBlend = 0;
      if (!skel || !skel.data || !skel.data.defaultSkin) return;
      const tCfg = SHITTIM_THEMES[themeName] || SHITTIM_THEMES.arona;
      const wanted = Array.isArray(tCfg.lipMouths) ? tCfg.lipMouths : [];
      if (!wanted.length) return;
      const skin = skel.data.defaultSkin;
      const allMouthSlots = [];
      const byName = new Map();
      for (let i = 0; i < skel.slots.length; i++) {
        const slotName = skel.slots[i].data.name || "";
        const atts = [];
        skin.getAttachmentsForSlot(i, atts);
        let isMouthSlot = /^(mouse|mouth)(_\d+)?$/i.test(slotName);
        for (const entry of atts) {
          if (!entry || !entry.attachment) continue;
          const aName = entry.name || entry.attachment.name || "";
          if (/^(mouse|mouth)_\d+$/i.test(aName)) {
            isMouthSlot = true;
            if (!byName.has(aName)) byName.set(aName, { slotIndex: i, attachment: entry.attachment });
          }
        }
        if (isMouthSlot) allMouthSlots.push(i);
      }
      const shapes = wanted.map((n) => byName.get(n)).filter(Boolean);
      if (shapes.length >= 2 && allMouthSlots.length) {
        const mSlot = skel.slots[shapes[0].slotIndex];
        const mBone = mSlot && mSlot.bone && /^(mouse|mouth)(_\d+)?$/i.test(mSlot.bone.data.name || "") ? mSlot.bone : null;
        lipSyncData = { allMouthSlots, shapes, mouthBone: mBone };
      }
    }

    function applyCloseLipSync(dt) {
      if (!closeSkeleton || !lipSyncData || lipSyncData.shapes.length < 2) return null;
      const step = Math.max(0.016, Math.min(0.1, dt || 0.033));
      const active = ShittimVoice.isLipSyncActive();
      const mBone = lipSyncData.mouthBone;
      // Mouth_01 (worldRot ~91 deg) & Mouse_01 (worldRot ~76 deg): local X axis is UP/DOWN!
      const baseScaleX = mBone ? mBone.data.scaleX : 1;

      if (!active) {
        lipFast = 0;
        lipSlow = 0;
        lipOpen = 0;
        if (lipMorph > 0.001) {
          lipMorph = Math.max(0, lipMorph - step / 0.165);
        } else {
          lipMorph = 0;
          lipActiveBlend = Math.max(0, lipActiveBlend - step / 0.14);
        }
        if (lipActiveBlend <= 0.001 && lipMorph <= 0.001) {
          lipActiveBlend = 0;
          lipMorph = 0;
          if (mBone) mBone.scaleX = baseScaleX;
          return null;
        }
      } else {
        lipActiveBlend = Math.min(1, lipActiveBlend + step / 0.08);
        const raw = ShittimVoice.getLipLevel();
        const fastRate = raw > lipFast ? Math.min(1, step * 22) : Math.min(1, step * 13);
        lipFast += (raw - lipFast) * fastRate;
        lipSlow += (raw - lipSlow) * Math.min(1, step * 4.0);

        // Continuous syllable envelope (no abrupt binary jumps on open or close)
        const thresh = Math.max(0.068, lipSlow * 0.72);
        const targetOpen = Math.max(0, Math.min(1, (lipFast - thresh) / 0.19));
        const openRate = targetOpen > lipOpen ? Math.min(1, step * 18) : Math.min(1, step * 11);
        lipOpen += (targetOpen - lipOpen) * openRate;

        const targetMorph = lipOpen <= 0.04 ? 0 : Math.pow(lipOpen, 0.85);
        if (targetMorph > lipMorph) {
          lipMorph = Math.min(targetMorph, lipMorph + step / 0.125);
        } else {
          lipMorph = Math.max(targetMorph, lipMorph - step / 0.165);
        }
      }

      const closedShape = lipSyncData.shapes[0];
      const openShape = lipSyncData.shapes[1];
      const idleSlot = closeSkeleton.slots[closedShape.slotIndex];
      const idleAtt = idleSlot ? idleSlot.getAttachment() : null;

      for (const sIdx of lipSyncData.allMouthSlots) {
        if (closeSkeleton.slots[sIdx]) closeSkeleton.slots[sIdx].setAttachment(null);
      }

      // Smooth handoff between Idle_01 resting mouth and speaking-closed mouth
      if (lipMorph <= 0.01) {
        if (mBone) mBone.scaleX = baseScaleX;
        const s0 = closeSkeleton.slots[closedShape.slotIndex];
        if (!s0) return null;
        const b = lipActiveBlend * lipActiveBlend * (3 - 2 * lipActiveBlend);
        if (b >= 0.99 || !idleAtt || idleAtt === closedShape.attachment) {
          s0.setAttachment(closedShape.attachment);
          s0.color.a = 1;
          return null;
        }
        s0.setAttachment(closedShape.attachment);
        s0.color.a = b;
        return {
          prev: { slotIndex: closedShape.slotIndex, attachment: idleAtt },
          curr: closedShape,
          prevAlpha: 1 - b,
          prevScaleX: baseScaleX,
          currScaleX: baseScaleX,
        };
      }

      // Zone A (0.01..0.34): Closed line <-> thin vertical slit / half-open cross-fade
      if (lipMorph < 0.34) {
        const u = lipMorph / 0.34;
        const t = u * u * (3 - 2 * u);
        const openScaleX = baseScaleX * (0.22 + 0.30 * t);
        if (mBone) mBone.scaleX = openScaleX;
        const sOpen = closeSkeleton.slots[openShape.slotIndex];
        if (!sOpen) return null;
        sOpen.setAttachment(openShape.attachment);
        sOpen.color.a = t;
        return {
          prev: closedShape,
          curr: openShape,
          prevAlpha: 1 - t,
          prevScaleX: baseScaleX,
          currScaleX: openScaleX,
        };
      }

      // Zone B (0.34..1.00): Half-open vertical aperture -> full open (up & down)
      const u2 = Math.min(1, (lipMorph - 0.34) / 0.66);
      const t2 = u2 * u2 * (3 - 2 * u2);
      if (mBone) mBone.scaleX = baseScaleX * (0.52 + 0.48 * t2);
      const s1 = closeSkeleton.slots[openShape.slotIndex];
      if (s1) { s1.setAttachment(openShape.attachment); s1.color.a = 1; }
      return null;
    }

    function drawLipCrossFadeOverlay(cf, sprCam) {
      if (!closeSkeleton || !cf || !cf.prev || cf.prevAlpha <= 0.03) return;
      const slots = closeSkeleton.slots;
      const savedA = new Array(slots.length);
      for (let i = 0; i < slots.length; i++) {
        savedA[i] = slots[i].color.a;
        slots[i].color.a = 0;
      }
      const mBone = lipSyncData ? lipSyncData.mouthBone : null;
      const prevSlot = slots[cf.prev.slotIndex];
      const currSlot = slots[cf.curr.slotIndex];
      if (prevSlot) {
        if (mBone && typeof cf.prevScaleX === "number") {
          mBone.scaleX = cf.prevScaleX;
          closeSkeleton.updateWorldTransform(window.spine.Physics.pose);
        }
        prevSlot.setAttachment(cf.prev.attachment);
        prevSlot.color.a = cf.prevAlpha;
        drawSkeletonWithHolo(closeSkeleton, closeIsPma, sprCam, 0, 0, closeAlpha);
      }
      for (let i = 0; i < slots.length; i++) slots[i].color.a = savedA[i];
      if (prevSlot && prevSlot !== currSlot) prevSlot.setAttachment(null);
      if (currSlot) currSlot.setAttachment(cf.curr.attachment);
      if (mBone && typeof cf.currScaleX === "number") {
        mBone.scaleX = cf.currScaleX;
        closeSkeleton.updateWorldTransform(window.spine.Physics.pose);
      }
    }

)HTML";

  html += R"HTML(    function tick(now) {
      rafId = 0;
      if (!shouldRun()) return;
      rafId = requestAnimationFrame(tick);
      const cfgFps = getClassroomFps();
      let frameMs = cfgFps === 0 ? 0 : (1000 / cfgFps);
      const inHoloTransition = closeMode === "react" || closeMode === "demat" || closeMode === "mat" || closeMode === "exiting";
      const inMotionBoost = inHoloTransition || Boolean(stageCenterAnim) || now < motionBoostUntil;
      if (inMotionBoost && frameMs > (1000 / 60)) {
        frameMs = 1000 / 60;
      } else if (!inMotionBoost && now < scrollThrottleUntil) {
        frameMs = Math.min(Math.max(frameMs * 2, 66), 84);
      }
      if (frameMs > 0 && lastDraw && (now - lastDraw) < frameMs) return;

      const dt = Math.min(Math.max((now - lastStep) / 1000, 0), 0.1);
      lastStep = now;
      lastDraw = now;
      renderFrame(dt);
      if (inMotionBoost) applyBubbleConfig();
    }

    function destroy() {
      loadToken++;
      disposeCloseUp();
      stopLoop();
      ready = false;
      studioPaused = false;
      backdrop.classList.remove("live-active");
      try { if (assetManager) assetManager.dispose(); } catch (_) {}
      try { if (shader) shader.dispose(); } catch (_) {}
      try { if (batcher) batcher.dispose(); } catch (_) {}
      if (gl) {
        releaseHoloFbo();
        try { if (holoComp) { if (holoComp.prog) gl.deleteProgram(holoComp.prog); if (holoComp.vbo) gl.deleteBuffer(holoComp.vbo); } } catch (_) {}
        try { if (holoTri) { if (holoTri.prog) gl.deleteProgram(holoTri.prog); if (holoTri.vbo) gl.deleteBuffer(holoTri.vbo); } } catch (_) {}
        try {
          const ext = gl.getExtension("WEBGL_lose_context");
          if (ext) ext.loseContext();
        } catch (_) {}
      }
      if (canvas && canvas.parentNode) canvas.parentNode.removeChild(canvas);
      canvas = null;
      gl = null;
      shader = null;
      holoComp = null;
      holoFbo = null;
      holoTri = null;
      batcher = null;
      renderer = null;
      assetManager = null;
      mvp = null;
      closeMvp = null;
      tmpVec = null;
      skeleton = null;
      animState = null;
      lastRoomCam = null;
      bgSlotNames = new Set();
      updateLiveStatus("");
      onStateChanged();
    }

    function initGl() {
      if (gl && canvas) return true;
      canvas = document.createElement("canvas");
      canvas.id = "spineCanvas";
      spineHost.innerHTML = "";
      spineHost.appendChild(canvas);

      const cfg = {
        alpha: false,
        depth: false,
        stencil: false,
        antialias: false,
        premultipliedAlpha: false,
        preserveDrawingBuffer: false,
        powerPreference: state.gpuPreference === "dgpu" ? "high-performance" : "low-power",
      };
      gl = canvas.getContext("webgl2", cfg) || canvas.getContext("webgl", cfg);
      if (!gl) return false;

      gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
      if (window.spine.GLTexture) window.spine.GLTexture.DISABLE_UNPACK_PREMULTIPLIED_ALPHA_WEBGL = true;
      shader = window.spine.Shader.newTwoColoredTextured(gl);
      try { holoComp = createHoloCompPipeline(); } catch (_) { holoComp = null; }
      try { holoTri = createHoloTriPipeline(); } catch (_) { holoTri = null; }
      holoFbo = null;
      batcher = new window.spine.PolygonBatcher(gl);
      renderer = new window.spine.SkeletonRenderer(gl);
      mvp = new window.spine.Matrix4();
      closeMvp = new window.spine.Matrix4();
      tmpVec = new window.spine.Vector2();
      return true;
    }

    function pickIdleForTheme(themeName, skelData, forceRandom = false) {
      const wanted = getDevCfg(themeName).stage.idle;
      if (!forceRandom && wanted && wanted !== "random" && skelData.findAnimation(wanted)) {
        lastIdleByTheme[themeName] = wanted;
        return wanted;
      }
      const cfg = SHITTIM_THEMES[themeName] || SHITTIM_THEMES.arona;
      const available = cfg.idles.filter((n) => Boolean(skelData.findAnimation(n)));
      if (!available.length) {
        const fallback = skelData.animations.find((a) => /^Idle_\d+$/i.test(a.name))
          || skelData.animations.find((a) => !/^Dummy$/i.test(a.name) && !/^Idle_background/i.test(a.name))
          || skelData.animations[0];
        return fallback ? fallback.name : null;
      }
      const prev = lastIdleByTheme[themeName];
      const pool = (available.length > 1 && prev) ? available.filter((n) => n !== prev) : available;
      const chosen = pool[Math.floor(Math.random() * pool.length)];
      lastIdleByTheme[themeName] = chosen;
      return chosen;
    }

    function resolveTouchAnims(skelData, idle) {
      touchAAnim = idle
        ? (skelData.findAnimation(idle + "_Touch_A")
            ? (idle + "_Touch_A")
            : (idle === "Idle_04" && skelData.findAnimation("Idle_04_Touch_Add") ? "Idle_04_Touch_Add" : null))
        : null;
      touchMAnim = (idle && skelData.findAnimation(idle + "_Touch_M")) ? (idle + "_Touch_M") : null;
    }

    function computeCharFocus(sp, skelData, chosenIdle) {
      try {
        const probe = new sp.Skeleton(skelData);
        const probeSt = new sp.AnimationState(new sp.AnimationStateData(skelData));
        const bgNames = new Set();
        probe.setToSetupPose();
        if (skelData.findAnimation("Idle_background_00")) {
          probeSt.setAnimation(0, "Idle_background_00", true);
          probeSt.update(0.1);
          probeSt.apply(probe);
          for (const s of probe.slots) {
            const nm = s.data.name || "";
            const isFurniture = !/wateringpot/i.test(nm) && /(?:^|_)(?:desk|chair|pot\d*|pot_night)(?:$|_)/i.test(nm);
            if (isFurniture || (s.getAttachment() && s.color.a > 0.01)) bgNames.add(nm);
          }
        }
        bgSlotNames = bgNames;
        probe.setToSetupPose();
        probeSt.clearTracks();
        if (skelData.findAnimation("Idle_background_00")) probeSt.setAnimation(0, "Idle_background_00", true);
        if (chosenIdle && skelData.findAnimation(chosenIdle)) probeSt.setAnimation(1, chosenIdle, true);
        probeSt.update(0.1);
        probeSt.apply(probe);
        probe.updateWorldTransform(sp.Physics.reset);
        const mkBox = () => ({ minX: 1e9, maxX: -1e9, minY: 1e9, maxY: -1e9, hits: 0, hasCoat: false });
        const addPt = (box, vx, vy) => {
          if (vx < box.minX) box.minX = vx; if (vx > box.maxX) box.maxX = vx;
          if (vy < box.minY) box.minY = vy; if (vy > box.maxY) box.maxY = vy;
        };
        const allBox = mkBox();
        const grp00 = mkBox();
        const grp01 = mkBox();
        const verts = new Float32Array(256);
        for (const s of probe.slots) {
          const att = s.getAttachment();
          if (!att || s.color.a <= 0.01 || bgNames.has(s.data.name)) continue;
          const bName = (s.bone && s.bone.data && s.bone.data.name || "").toLowerCase();
          if (bName === "root" || bName.includes("shadow")) continue;
          const aName = att.name || s.data.name || "";
          const sName = (s.data.name || "") + " " + aName;
          const grp = /^[A-Za-z]_01(?:$|[^0-9])/i.test(aName) ? grp01
            : (/^[A-Za-z]_00(?:$|[^0-9])/i.test(aName) ? grp00 : null);
          if (grp && /coat/i.test(sName)) grp.hasCoat = true;
          if (sp.MeshAttachment && att instanceof sp.MeshAttachment && att.worldVerticesLength >= 6) {
            const len = att.worldVerticesLength;
            const buf = len <= verts.length ? verts : new Float32Array(len);
            att.computeWorldVertices(s, 0, len, buf, 0, 2);
            for (let v = 0; v < len; v += 2) {
              addPt(allBox, buf[v], buf[v + 1]);
              if (grp) addPt(grp, buf[v], buf[v + 1]);
            }
            allBox.hits++; if (grp) grp.hits++;
          } else if (sp.RegionAttachment && att instanceof sp.RegionAttachment) {
            att.computeWorldVertices(s, verts, 0, 2);
            for (let v = 0; v < 8; v += 2) {
              addPt(allBox, verts[v], verts[v + 1]);
              if (grp) addPt(grp, verts[v], verts[v + 1]);
            }
            allBox.hits++; if (grp) grp.hits++;
          }
        }
        const toAnchor = (box) => {
          const cx = (box.minX + box.maxX) * 0.5;
          const h = box.maxY - box.minY;
          const halfW = Math.min((box.maxX - box.minX) * 0.28, 68);
          return { x: cx, y: (box.minY + box.maxY) * 0.5, leftX: cx - halfW, rightX: cx + halfW, torsoY: box.minY + h * 0.55 };
        };
        if (allBox.hits > 0) {
          const res = toAnchor(allBox);
          if (grp00.hits >= 3 && grp01.hits >= 3) {
            const a0 = toAnchor(grp00);
            const a1 = toAnchor(grp01);
            if (Math.abs(a0.x - a1.x) > 40) {
              if (grp01.hasCoat && !grp00.hasCoat) {
                res.plana = a1;
                res.arona = a0;
              } else {
                res.plana = a0;
                res.arona = a1;
              }
            }
          }
          return res;
        }
      } catch (_) {}
      return { x: -580, y: 420, leftX: -640, rightX: -520, torsoY: 460 };
    }

    async function loadTheme(themeName) {
      const token = ++loadToken;
      disposeCloseUp();
      ready = false;
      studioPaused = false;
      lastRoomCam = null;
      bgSlotNames = new Set();
      stopLoop();
      updateLiveStatus("Loading...");

      try {
        const sp = await ensureRuntime();
        if (token !== loadToken || !state.liveEnabled) return;
        if (!initGl()) throw new Error("WebGL unavailable");

        if (assetManager) {
          try { assetManager.dispose(); } catch (_) {}
        }
        assetManager = new sp.AssetManager(gl);

        const themeCfg = SHITTIM_THEMES[themeName] || SHITTIM_THEMES.arona;
        const skelUrl = SHITTIM_BASE + themeCfg.workpage + ".skel";
        const atlasUrl = SHITTIM_BASE + themeCfg.workpage + ".atlas";

        assetManager.loadBinary(skelUrl);
        assetManager.loadTextureAtlas(atlasUrl);
        await assetManager.loadAll();

        if (token !== loadToken || !state.liveEnabled || !gl) return;

        const atlas = assetManager.get(atlasUrl);
        const skelBytes = assetManager.get(skelUrl);
        if (!atlas || !skelBytes) throw new Error("Missing classroom data");

        isPma = Boolean(atlas.pages && atlas.pages.some((p) => p.pma));
        const loader = new sp.AtlasAttachmentLoader(atlas);
        const binary = new sp.SkeletonBinary(loader);
        const skelData = binary.readSkeletonData(skelBytes);

        skeleton = new sp.Skeleton(skelData);
        const stateData = new sp.AnimationStateData(skelData);
        stateData.defaultMix = 0.2;
        animState = new sp.AnimationState(stateData);
        animState.addListener({ complete: onClassroomIdleLoopComplete });

        const bgAnim = skelData.findAnimation("Idle_background_00") ? "Idle_background_00" : null;
        idleAnim = pickIdleForTheme(themeName, skelData);
        resolveTouchAnims(skelData, idleAnim);

        skeleton.setToSetupPose();
        if (bgAnim) animState.setAnimation(0, bgAnim, true);
        if (idleAnim && skelData.findAnimation(idleAnim)) animState.setAnimation(1, idleAnim, true);
        rollCompanionIdle(themeName, skelData);
        animState.apply(skeleton);
        skeleton.updateWorldTransform(sp.Physics.reset);

        bounds = CLASSROOM_STAGE_BOUNDS;
        charFocus = computeCharFocus(sp, skelData, idleAnim);
        camAnchorX = getStageCenterNorm();

        ready = true;
        backdrop.classList.add("live-active");
        updateStageHint();
        renderFrame(0);
        syncLoop();
        scheduleClassroomIdleVoices();
        onStateChanged();
      } catch (err) {
        if (token !== loadToken) return;
        destroy();
        state.liveEnabled = false;
        updateLiveToggleUi();
        const reason = err && err.message ? err.message : (typeof err === "object" ? JSON.stringify(err) : String(err || "unknown"));
        showToast("Live classroom fallback: " + reason, "info");
      }
    }

)HTML";

  html += R"HTML(    async function ensureCloseUpLoaded(themeName) {
      if (closeSkeleton && closeThemeLoaded === themeName) return true;
      if (closeFailed) return false;
      if (closeLoadPromise) return closeLoadPromise;

      const token = ++closeToken;
      const myLoadToken = loadToken;
      const cfg = SHITTIM_THEMES[themeName] || SHITTIM_THEMES.arona;

      closeLoadPromise = (async () => {
        try {
          const sp = await ensureRuntime();
          if (token !== closeToken || myLoadToken !== loadToken || !state.liveEnabled || !gl) return false;
          if (closeAssetManager) {
            try { closeAssetManager.dispose(); } catch (_) {}
          }
          closeAssetManager = new sp.AssetManager(gl);
          const skelUrl = SHITTIM_BASE + cfg.closeup + ".skel";
          const atlasUrl = SHITTIM_BASE + cfg.closeup + ".atlas";
          closeAssetManager.loadBinary(skelUrl);
          closeAssetManager.loadTextureAtlas(atlasUrl);
          await closeAssetManager.loadAll();

          if (token !== closeToken || myLoadToken !== loadToken || !state.liveEnabled || !gl) return false;
          const atlas = closeAssetManager.get(atlasUrl);
          const skelBytes = closeAssetManager.get(skelUrl);
          if (!atlas || !skelBytes) throw new Error("Missing close-up data");

          closeIsPma = Boolean(atlas.pages && atlas.pages.some((p) => p.pma));
          const skelData = new sp.SkeletonBinary(new sp.AtlasAttachmentLoader(atlas)).readSkeletonData(skelBytes);
          closeSkeleton = new sp.Skeleton(skelData);
          const stData = new sp.AnimationStateData(skelData);
          stData.defaultMix = 0.16;
          closeAnimState = new sp.AnimationState(stData);

          closeSkeleton.setToSetupPose();
          if (skelData.findAnimation("Idle_01")) closeAnimState.setAnimation(0, "Idle_01", true);
          closeAnimState.apply(closeSkeleton);
          closeSkeleton.updateWorldTransform(sp.Physics.reset);

          const off = new sp.Vector2();
          const sz = new sp.Vector2();
          closeSkeleton.getBounds(off, sz, []);
          if (sz.x > 100 && sz.y > 100) {
            closeBounds = { x: off.x, y: off.y, w: sz.x, h: sz.y };
          }
          touchEyeBone = closeSkeleton.findBone("Touch_Eye") || null;
          touchPointBone = closeSkeleton.findBone("Touch_Point") || null;
          initCloseUpLipSync(closeSkeleton, themeName);
          closeThemeLoaded = themeName;
          return true;
        } catch (_) {
          closeFailed = true;
          return false;
        } finally {
          closeLoadPromise = null;
        }
      })();
      return closeLoadPromise;
    }

    function playGuarded(st, data, track, name, loop) {
      if (st && data && name && data.findAnimation(name)) {
        st.setAnimation(track, name, loop);
        return true;
      }
      return false;
    }

    function playClassroomTouch() {
      if (!ready || !animState || !skeleton) return;
      const data = skeleton.data;
      if (touchAAnim && data.findAnimation(touchAAnim)) {
        animState.setAnimation(2, touchAAnim, false);
        animState.addEmptyAnimation(2, 0.25, 0);
      }
      if (touchMAnim && data.findAnimation(touchMAnim)) {
        animState.setAnimation(3, touchMAnim, false);
        animState.addEmptyAnimation(3, 0.25, 0);
      }
      if (companionIdleAnim) {
        const cA = companionIdleAnim + "_Touch_A";
        const cM = companionIdleAnim + "_Touch_M";
        if (data.findAnimation(cA)) { animState.setAnimation(5, cA, false); animState.addEmptyAnimation(5, 0.25, 0); }
        if (data.findAnimation(cM)) { animState.setAnimation(6, cM, false); animState.addEmptyAnimation(6, 0.25, 0); }
      }
    }

    // Blue Archive 3-beat hologram teleport: React -> Dematerialize seated -> Materialize _spr
    async function enterCloseUp() {
      if (!ready || !animState || closeMode !== "idle") return;
      const myLoadToken = loadToken;
      const totalMs = Math.max(400, Number(getDevCfg().stage.holoDurationMs) || 1000);
      const reactMs = Math.max(120, Math.round(totalMs * 0.30));
      const dematMs = Math.max(120, Math.round(totalMs * 0.28));
      const tCfg = SHITTIM_THEMES[state.theme] || SHITTIM_THEMES.arona;

      // Beat 1: React (~300ms) with static classroom behind
      clearIdleVoiceTimers();
      closeMode = "react";
      seatedHoloMix = 0;
      seatedHoloGlow = 0;
      seatedAlpha = 1;
      playClassroomTouch();
      const idleProf = tCfg.idleVoices && tCfg.idleVoices[idleAnim];
      const activeComp = (companionProfile && companionIdleAnim === companionProfile.anim) ? companionProfile : null;
      const exitPool = (activeComp && Array.isArray(activeComp.exitPool) && activeComp.exitPool.length)
        ? activeComp.exitPool
        : (idleProf && Array.isArray(idleProf.exitPool) && idleProf.exitPool.length ? idleProf.exitPool : null);
      const exitVoice = exitPool ? pickIdleVoiceFrom(exitPool) : tCfg.sitExitVoice;
      let exitDone = false;
      let pendingWorkIn = null;
      const buildWorkInGroups = (items) => {
        const groups = [];
        const byGroup = new Map();
        for (const item of items) {
          if (!item) continue;
          const g = item.group ? String(item.group) : "";
          const step = { voice: item.voice, voiceNext: item.voiceNext || "", expression: item.expression, text: item.text, lipSync: true };
          if (g) {
            if (!byGroup.has(g)) {
              const arr = [];
              byGroup.set(g, arr);
              groups.push({ sequence: arr });
            }
            byGroup.get(g).push(step);
          } else {
            groups.push(step);
          }
        }
        return groups;
      };
      const playWorkInNow = () => {
        workInPending = false;
        if (myLoadToken !== loadToken || !ready || !state.liveEnabled || (closeMode !== "mat" && closeMode !== "active")) return;
        const devWorkIns = getDevCfg().workIns;
        const pool = (Array.isArray(devWorkIns) && devWorkIns.length) ? buildWorkInGroups(devWorkIns) : tCfg.workInVoices;
        if (pool && pool.length) {
          const pick = pool[Math.floor(Math.random() * pool.length)];
          playCloseUpVoiceEntry(pick, 3200);
        }
      };
      const exitStarted = exitVoice ? ShittimVoice.play(exitVoice, () => {
        exitDone = true;
        if (pendingWorkIn) {
          const fn = pendingWorkIn;
          pendingWorkIn = null;
          fn();
        } else {
          hideSpeech(350);
        }
      }) : false;
      if (exitStarted) {
        if (!setClassroomVoiceSpeech(exitVoice)) setSpeech(tCfg.reactLine || "Oh!");
      } else {
        exitDone = true;
        if (!setClassroomVoiceSpeech(exitVoice)) setSpeech(tCfg.reactLine || "Oh!");
      }
      const loadTask = ensureCloseUpLoaded(state.theme);

      await new Promise((r) => { transitionTimer = setTimeout(r, reactMs); });
      transitionTimer = 0;
      if (myLoadToken !== loadToken || !ready || !state.liveEnabled || closeMode !== "react") return;

      // Beat 2: Dematerialize seated character (~280ms)
      closeMode = "demat";
      holoPhaseStart = performance.now();
      holoPhaseClockStart = holoClock;
      await new Promise((r) => { transitionTimer = setTimeout(r, dematMs); });
      transitionTimer = 0;
      const ok = await loadTask;

      if (myLoadToken !== loadToken || !ready || !state.liveEnabled || closeMode !== "demat") return;
      if (!ok || !closeSkeleton || !closeAnimState) {
        closeMode = "idle";
        seatedHoloMix = 0;
        seatedHoloGlow = 0;
        seatedAlpha = 1;
        const b = el("speechBubble");
        if (b) b.style.opacity = "";
        setDefaultSpeech();
        return;
      }

      // Hide seated character cleanly while keeping Idle_background_00 static behind
      animState.clearTrack(2);
      animState.clearTrack(3);
      animState.clearTrack(4);
      animState.clearTrack(5);
      animState.clearTrack(6);
      animState.setEmptyAnimation(1, 0.04);
      seatedHoloMix = 0;
      seatedHoloGlow = 0;
      seatedAlpha = 0;

      // Beat 3: Materialize _spr (~420ms) white-core + neon pink/cyan bloom -> full color
      const cData = closeSkeleton.data;
      closeAnimState.clearTracks();
      closeSkeleton.setToSetupPose();
      activeExpr = "";
      playGuarded(closeAnimState, cData, 0, "Idle_01", true);

      closeAlpha = 0.05;
      holoMix = 1.0;
      holoGlowAmt = 1.0;
      closeMode = "mat";
      holoPhaseStart = performance.now();
      holoPhaseClockStart = holoClock;
      setDefaultSpeech();
      if (exitDone) playWorkInNow();
      else { workInPending = true; pendingWorkIn = playWorkInNow; }
      updateStageHint();
      onStateChanged();
    }

    function restoreSeated() {
      if (ready && animState && skeleton && idleAnim && skeleton.data.findAnimation(idleAnim)) {
        animState.clearTrack(2);
        animState.clearTrack(3);
        animState.clearTrack(5);
        animState.clearTrack(6);
        skeleton.setToSetupPose();
        animState.setAnimation(1, idleAnim, true);
        if (companionIdleAnim && skeleton.data.findAnimation(companionIdleAnim)) {
          animState.setAnimation(4, companionIdleAnim, true);
        } else {
          animState.clearTrack(4);
        }
        animState.apply(skeleton);
        if (window.spine) skeleton.updateWorldTransform(window.spine.Physics.reset);
      }
    }

    function replayTransition() {
      if (!ready || !animState) return;
      clearCloseTimers();
      talkToken++;
      closeSpeaking = false;
      workInPending = false;
      ShittimVoice.stop();
      patting = false;
      patPointerId = -1;
      looking = false;
      lookPointerId = -1;
      closeAlpha = 0;
      holoMix = 0;
      holoGlowAmt = 0;
      seatedHoloMix = 0;
      seatedHoloGlow = 0;
      seatedAlpha = 1;
      closeMode = "idle";
      restoreSeated();
      enterCloseUp();
    }

    let voiceCueTimers = [];
    let maxExprTrack = 6;

    function clearVoiceCues() {
      for (const tid of voiceCueTimers) clearTimeout(tid);
      voiceCueTimers = [];
    }

    function applyExpressionLayers(spec, mixOut = 0.25, fromTalk = true) {
      if (!closeSkeleton || !closeAnimState || !spec) return false;
      const d = closeSkeleton.data;
      let applied = false;
      if (spec.expression != null && spec.expression !== "") {
        if (setExpression(spec.expression, mixOut, fromTalk)) applied = true;
      }
      if (spec.overlay && d.findAnimation(String(spec.overlay))) {
        closeAnimState.setAnimation(4, String(spec.overlay), false);
        const holdSec = Math.max(0.05, (Number(spec.overlayHoldMs) || 260) / 1000);
        closeAnimState.addEmptyAnimation(4, 0.2, holdSec);
        applied = true;
      }
      if (Array.isArray(spec.layers)) {
        let nextTrack = 5;
        for (const layer of spec.layers) {
          if (!layer || !layer.anim || !d.findAnimation(String(layer.anim))) continue;
          const tr = Number.isInteger(layer.track) ? layer.track : nextTrack++;
          if (tr > maxExprTrack) maxExprTrack = tr;
          closeAnimState.setAnimation(tr, String(layer.anim), Boolean(layer.loop));
          if (!layer.loop && layer.holdMs != null) {
            closeAnimState.addEmptyAnimation(tr, Number(layer.mixOut) || 0.22, Math.max(0, Number(layer.holdMs) / 1000));
          }
          applied = true;
        }
      }
      return applied;
    }

    let blinkClearTimer = 0;
    let blinkOpenTimer = 0;

    function clearBlinkTimer() {
      if (blinkClearTimer) { clearTimeout(blinkClearTimer); blinkClearTimer = 0; }
      if (blinkOpenTimer) { clearTimeout(blinkOpenTimer); blinkOpenTimer = 0; }
    }

    function setExpression(code, mixOut = 0.55, fromTalk = false) {
      if (!closeSkeleton || !closeAnimState) return false;
      const hadPendingBlink = Boolean(blinkClearTimer || blinkOpenTimer);
      clearBlinkTimer();
      if (hadPendingBlink && code) {
        closeAnimState.setEmptyAnimation(4, 0.12);
      }
      if (!fromTalk) {
        talkToken++;
        clearVoiceCues();
        if (talkResetTimer) { clearTimeout(talkResetTimer); talkResetTimer = 0; }
      }
      if (!code) {
        const hadExpr = Boolean(activeExpr);
        const blinkAnim = (fromTalk && hadExpr) ? closeSkeleton.data.findAnimation("Eye_Close_01") : null;
        if (blinkAnim) {
          const myTok = talkToken;
          const rawDur = Number(blinkAnim.duration) || 0;
          const blink = closeAnimState.setAnimation(4, "Eye_Close_01", false);
          if (blink) {
            blink.mixDuration = 0.08;
            if (rawDur > 0.04) {
              blink.timeScale = Math.min(1.0, Math.max(0.45, rawDur / 0.16));
            }
          }
          for (let tr = 5; tr <= maxExprTrack; tr++) {
            closeAnimState.setEmptyAnimation(tr, Math.max(0.28, mixOut * 0.85));
          }
          blinkClearTimer = setTimeout(() => {
            blinkClearTimer = 0;
            if (myTok !== talkToken || !closeSkeleton || !closeAnimState) return;
            closeAnimState.setEmptyAnimation(3, 0.06);
          }, 110);
          blinkOpenTimer = setTimeout(() => {
            blinkOpenTimer = 0;
            if (myTok !== talkToken || !closeSkeleton || !closeAnimState) return;
            closeAnimState.setEmptyAnimation(4, 0.18);
          }, 240);
        } else {
          closeAnimState.setEmptyAnimation(3, Math.max(0.25, mixOut));
          for (let tr = 5; tr <= maxExprTrack; tr++) {
            closeAnimState.setEmptyAnimation(tr, Math.max(0.25, mixOut * 0.85));
          }
        }
        activeExpr = "";
        onStateChanged();
        return true;
      }
      const animName = String(code);
      if (closeSkeleton.data.findAnimation(animName)) {
        const entry = closeAnimState.setAnimation(3, animName, false);
        if (entry) entry.mixDuration = 0.28;
        activeExpr = animName;
        onStateChanged();
        return true;
      }
      return false;
    }

    function updatePointerNorm(clientX, clientY) {
      const cx = closeScreenRect ? (closeScreenRect.x0 + closeScreenRect.x1) * 0.5 : window.innerWidth * getStageCenterNorm();
      const cy = closeScreenRect ? (closeScreenRect.y0 + (closeScreenRect.y1 - closeScreenRect.y0) * 0.34) : window.innerHeight * 0.38;
      pointerNormX = Math.max(-1, Math.min(1, (clientX - cx) / Math.max(160, window.innerWidth * 0.22)));
      pointerNormY = Math.max(-1, Math.min(1, (cy - clientY) / Math.max(140, window.innerHeight * 0.28)));
    }

    // Pat & Look strictly stay on tracks 1-2 + bone tracking (never touch track 3 expression)
)HTML";

  html += R"HTML(    function startPat() {
      if (!closeSkeleton || !closeAnimState || patting || closeSpeaking || workInPending) return;
      patting = true;
      const cData = closeSkeleton.data;
      playGuarded(closeAnimState, cData, 1, "Pat_01_A", true);
      playGuarded(closeAnimState, cData, 2, "Pat_01_M", true);
    }

    function endPat() {
      if (!patting) return;
      patting = false;
      patPointerId = -1;
      if (!closeSkeleton || !closeAnimState) return;
      const cData = closeSkeleton.data;
      if (playGuarded(closeAnimState, cData, 1, "PatEnd_01_A", false)) {
        closeAnimState.addEmptyAnimation(1, 0.25, 0);
      } else {
        closeAnimState.setEmptyAnimation(1, 0.2);
      }
      if (playGuarded(closeAnimState, cData, 2, "PatEnd_01_M", false)) {
        closeAnimState.addEmptyAnimation(2, 0.25, 0);
      } else {
        closeAnimState.setEmptyAnimation(2, 0.2);
      }
    }

    function startLook(pid) {
      clearPendingHold();
      if (!closeSkeleton || !closeAnimState || looking || closeSpeaking || workInPending) return;
      looking = true;
      lookPointerId = pid;
      const cData = closeSkeleton.data;
      playGuarded(closeAnimState, cData, 1, "Look_01_A", false);
      playGuarded(closeAnimState, cData, 2, "Look_01_M", false);
    }

    function endLook() {
      if (!looking) return;
      looking = false;
      lookPointerId = -1;
      if (!closeSkeleton || !closeAnimState) return;
      const cData = closeSkeleton.data;
      if (playGuarded(closeAnimState, cData, 1, "LookEnd_01_A", false)) {
        closeAnimState.addEmptyAnimation(1, 0.25, 0);
      } else {
        closeAnimState.setEmptyAnimation(1, 0.2);
      }
      if (playGuarded(closeAnimState, cData, 2, "LookEnd_01_M", false)) {
        closeAnimState.addEmptyAnimation(2, 0.25, 0);
      } else {
        closeAnimState.setEmptyAnimation(2, 0.2);
      }
    }

    function playCloseUpVoiceEntry(rawEntry, fallbackResetMs = 2500) {
      const entry = typeof rawEntry === "string" ? { voice: rawEntry, lipSync: true } : rawEntry;
      if (!entry) return;
      const steps = Array.isArray(entry.sequence) && entry.sequence.length
        ? entry.sequence.map((s) => (typeof s === "string" ? { voice: s, lipSync: true } : s)).filter(Boolean)
        : entry.voiceNext
          ? [entry, { voice: entry.voiceNext, lipSync: entry.lipSync !== false }]
          : [entry];
      if (!steps.length) return;
      const myTalkToken = ++talkToken;
      clearPendingHold();
      clearVoiceCues();
      if (talkResetTimer) { clearTimeout(talkResetTimer); talkResetTimer = 0; }
      closeSpeaking = true;
      const resetWhenDone = (immediate = false) => {
        if (myTalkToken !== talkToken) return;
        closeSpeaking = false;
        clearVoiceCues();
        hideSpeech(immediate ? 0 : 420);
        if (talkResetTimer) { clearTimeout(talkResetTimer); talkResetTimer = 0; }
        if (immediate) {
          if (closeSkeleton && closeAnimState) setExpression("", 0.35, true);
        } else {
          talkResetTimer = setTimeout(() => {
            talkResetTimer = 0;
            if (myTalkToken !== talkToken) return;
            if (closeSkeleton && closeAnimState) setExpression("", 0.55, true);
          }, 260);
        }
      };

      const playStep = (idx) => {
        if (myTalkToken !== talkToken) return;
        if (idx >= steps.length) { resetWhenDone(false); return; }
        const step = steps[idx];
        clearVoiceCues();
        if (step.text) setSpeech(step.text);
        let hasVisual = false;
        if (Array.isArray(step.cues) && step.cues.length && closeSkeleton && closeAnimState) {
          hasVisual = true;
          for (const cue of step.cues) {
            if (!cue) continue;
            const atMs = Math.max(0, Number(cue.atMs) || 0);
            const runCue = () => {
              if (myTalkToken !== talkToken || !closeSkeleton || !closeAnimState) return;
              applyExpressionLayers(cue, 0.22, true);
            };
            if (atMs <= 0) runCue();
            else voiceCueTimers.push(setTimeout(runCue, atMs));
          }
        } else if (closeSkeleton && closeAnimState && (step.expression || step.overlay || (Array.isArray(step.layers) && step.layers.length))) {
          hasVisual = applyExpressionLayers(step, 0.25, true);
        }
        const onStepDone = (reason) => {
          if (myTalkToken !== talkToken) return;
          if (reason === "muted" || reason === "hidden") {
            resetWhenDone(true);
            return;
          }
          if (idx + 1 < steps.length) playStep(idx + 1);
          else resetWhenDone(false);
        };
        const startedAudio = step.voice
          ? ShittimVoice.play(step.voice, onStepDone, { lipSync: step.lipSync !== false })
          : false;
        if (!startedAudio) {
          if (hasVisual || step.text) {
            talkResetTimer = setTimeout(() => {
              talkResetTimer = 0;
              onStepDone();
            }, fallbackResetMs);
          } else {
            onStepDone();
          }
        }
      };
      playStep(0);
    }

    function triggerTalk(entryOverride = null) {
      if (!entryOverride && (closeSpeaking || workInPending)) return;
      const talks = getDevCfg().talks;
      const entry = entryOverride || (talks && talks.length ? talks[talkIdx++ % talks.length] : null);
      if (!entry) return;
      playCloseUpVoiceEntry(entry, 2500);
    }

    function triggerTestAnim(name) {
      if (!closeSkeleton || !closeAnimState) return false;
      const d = closeSkeleton.data;
      if (name === "Idle_01") return playGuarded(closeAnimState, d, 0, "Idle_01", true);
      if (name === "Eye_Close_01") {
        if (playGuarded(closeAnimState, d, 4, "Eye_Close_01", false)) {
          closeAnimState.addEmptyAnimation(4, 0.2, 0.25);
          return true;
        }
        return false;
      }
      const a = playGuarded(closeAnimState, d, 1, name + "_A", false);
      const m = playGuarded(closeAnimState, d, 2, name + "_M", false);
      if (a) closeAnimState.addEmptyAnimation(1, 0.25, 0);
      if (m) closeAnimState.addEmptyAnimation(2, 0.25, 0);
      return a || m;
    }

    function hasCloseAnim(name) {
      if (!closeSkeleton) return false;
      const d = closeSkeleton.data;
      if (name === "Idle_01" || name === "Eye_Close_01") return Boolean(d.findAnimation(name));
      return Boolean(d.findAnimation(name + "_A") || d.findAnimation(name + "_M"));
    }

    function backToClassroom() {
      clearCloseTimers();
      talkToken++;
      closeSpeaking = false;
      workInPending = false;
      ShittimVoice.stop();
      patting = false;
      patPointerId = -1;
      looking = false;
      lookPointerId = -1;
      holoMix = 0;
      holoGlowAmt = 0;
      seatedHoloMix = 0;
      seatedHoloGlow = 0;
      seatedAlpha = 1;
      const b = el("speechBubble");
      if (b) b.style.opacity = "";
      if (closeMode === "idle") return;

      if (!closeSkeleton || !closeAnimState) {
        closeMode = "idle";
        closeAlpha = 0;
        closeScreenRect = null;
        restoreSeated();
        updateStageHint();
        updateHitboxOverlay();
        scheduleClassroomIdleVoices();
        onStateChanged();
        return;
      }

      const cData = closeSkeleton.data;
      const playedA = playGuarded(closeAnimState, cData, 1, "LookEnd_01_A", false);
      const playedM = playGuarded(closeAnimState, cData, 2, "LookEnd_01_M", false);
      closeExitTimer = setTimeout(() => {
        closeExitTimer = 0;
        closeMode = "exiting";
        restoreSeated();
        updateStageHint();
        onStateChanged();
      }, (playedA || playedM) ? 180 : 0);
    }

    function applyClassroomIdle(wanted, forceRandom = false) {
      if (!ready || !skeleton || !animState) return;
      const next = (wanted === "random" || !wanted)
        ? pickIdleForTheme(state.theme, skeleton.data, forceRandom)
        : (skeleton.data.findAnimation(wanted) ? wanted : idleAnim);
      if (!next) return;
      idleAnim = next;
      resolveTouchAnims(skeleton.data, idleAnim);
      animState.clearTrack(2);
      animState.clearTrack(3);
      animState.clearTrack(5);
      animState.clearTrack(6);
      skeleton.setToSetupPose();
      rollCompanionIdle(state.theme, skeleton.data);
      if (closeMode === "idle") {
        animState.setAnimation(1, idleAnim, true);
        scheduleClassroomIdleVoices();
      }
      animState.apply(skeleton);
      if (window.spine) skeleton.updateWorldTransform(window.spine.Physics.reset);
      if (window.spine) charFocus = computeCharFocus(window.spine, skeleton.data, idleAnim);
      if (gl) renderFrame(0);
    }

    function handleStagePointerDown(e) {
      if (!ready || e.button !== 0) return;
      if (closeMode === "idle") {
        if (!hitTestClassroomCharacter(e.clientX, e.clientY)) return;
        enterCloseUp();
        return;
      }
      if (closeMode !== "active" || closeSpeaking || workInPending) return;
      updatePointerNorm(e.clientX, e.clientY);
      const hbs = getDevCfg().hitboxes;
      if (pointInRect(e.clientX, e.clientY, getHitboxRect(hbs.pat))) {
        clearPendingHold();
        patPointerId = e.pointerId;
        try { stageInteract.setPointerCapture(e.pointerId); } catch (_) {}
        startPat();
        return;
      }
      clearPendingHold();
      const inTalk = pointInRect(e.clientX, e.clientY, getHitboxRect(hbs.talk));
      try { stageInteract.setPointerCapture(e.pointerId); } catch (_) {}
      pendingHold = {
        pointerId: e.pointerId,
        startX: e.clientX,
        startY: e.clientY,
        inTalk,
        timer: setTimeout(() => startLook(e.pointerId), LOOK_HOLD_MS),
      };
    }

    function handleStagePointerMove(e) {
      if (patting && (patPointerId === -1 || e.pointerId === patPointerId)) {
        updatePointerNorm(e.clientX, e.clientY);
        return;
      }
      if (looking && (lookPointerId === -1 || e.pointerId === lookPointerId)) {
        updatePointerNorm(e.clientX, e.clientY);
        return;
      }
      if (pendingHold && e.pointerId === pendingHold.pointerId) {
        updatePointerNorm(e.clientX, e.clientY);
        if (Math.hypot(e.clientX - pendingHold.startX, e.clientY - pendingHold.startY) >= LOOK_DRAG_PX) {
          startLook(pendingHold.pointerId);
        }
      }
    }

    function handleStagePointerUp(e) {
      if (patting && (patPointerId === -1 || e.pointerId === patPointerId)) {
        try { stageInteract.releasePointerCapture(e.pointerId); } catch (_) {}
        endPat();
        return;
      }
      if (looking && (lookPointerId === -1 || e.pointerId === lookPointerId)) {
        try { stageInteract.releasePointerCapture(e.pointerId); } catch (_) {}
        endLook();
        return;
      }
      if (pendingHold && e.pointerId === pendingHold.pointerId) {
        const wasTalk = pendingHold.inTalk;
        clearPendingHold();
        try { stageInteract.releasePointerCapture(e.pointerId); } catch (_) {}
        if (wasTalk) triggerTalk();
      }
    }

    function handleKeyboardInteract() {
      if (!ready) return;
      if (closeMode === "idle") enterCloseUp();
      else if (closeMode === "active") triggerTalk();
    }

    function triggerReaction() {
      if (!ready || !animState) return;
      if (closeMode === "active") triggerTalk();
      else if (closeMode === "idle") playClassroomTouch();
    }

    function onLayoutChange(opts) {
      invalidateStageCenter();
      const target = getStageCenterNorm();
      if (opts && opts.animate && !REDUCED_MOTION && ready && gl && shouldRun()) {
        stageCenterAnim = { from: camAnchorX, to: target, start: performance.now(), duration: 280 };
        boostMotion(360);
        return;
      }
      stageCenterAnim = null;
      camAnchorX = target;
      if (opts && opts.boost) boostMotion(200);
      if (ready && gl) renderFrame(0);
      else updateHitboxOverlay();
      applyBubbleConfig();
    }

    function pauseForStudio() {
      studioPaused = true;
      closeSpeaking = false;
      workInPending = false;
      ShittimVoice.stop();
      ShittimBgm.pauseForStudio();
      syncLoop();
    }

    function resumeFromStudio(randomizeIdle = false) {
      studioPaused = false;
      if (closeMode !== "idle") {
        clearCloseTimers();
        talkToken++;
        closeSpeaking = false;
        workInPending = false;
        ShittimVoice.stop();
        patting = false; patPointerId = -1;
        looking = false; lookPointerId = -1;
        holoMix = 0; holoGlowAmt = 0;
        seatedHoloMix = 0; seatedHoloGlow = 0; seatedAlpha = 1;
        closeMode = "idle";
        closeAlpha = 0;
        closeScreenRect = null;
        releaseHoloFbo();
        restoreSeated();
        const b = el("speechBubble");
        if (b) b.style.opacity = "";
        updateStageHint();
        updateHitboxOverlay();
        scheduleClassroomIdleVoices();
        onStateChanged();
      }
      if (randomizeIdle && ready && skeleton && animState) {
        applyClassroomIdle("random", true);
      }
      ShittimBgm.resumeFromStudio();
      syncLoop();
    }

    function getStatus() {
      return {
        ready,
        inCloseUp: closeMode === "active" || closeMode === "mat",
        closeMode,
        activeExpr,
        idleAnim,
        looking,
        patting,
        holoMix,
        seatedHoloMix,
      };
    }
)HTML";

  html += R"HTML(
    function getBubbleAnchor(speaker) {
      if (closeMode === "active" || closeMode === "mat") {
        const cx = closeScreenRect
          ? (closeScreenRect.x0 + closeScreenRect.x1) * 0.5
          : window.innerWidth * getStageCenterNorm();
        const cy = closeScreenRect
          ? closeScreenRect.y0 + (closeScreenRect.y1 - closeScreenRect.y0) * 0.64
          : window.innerHeight * 0.68;
        return {
          mode: "closeup",
          tail: "top",
          x: Math.max(180, Math.min(window.innerWidth - 180, cx)),
          y: Math.max(120, Math.min(window.innerHeight - 120, cy)),
        };
      }
      if (lastRoomCam && charFocus && canvas) {
        const rect = canvas.getBoundingClientRect();
        if (rect.width > 0 && rect.height > 0) {
          const spk = (speaker || (state.theme === "plana" ? "plana" : "arona")).toLowerCase();
          const isDuo = Boolean(charFocus.arona && charFocus.plana);
          const target = isDuo ? (spk === "arona" ? charFocus.arona : charFocus.plana) : charFocus;
          const other = isDuo ? (spk === "arona" ? charFocus.plana : charFocus.arona) : null;
          const worldLeft = (typeof target.leftX === "number") ? target.leftX : (target.x - 65);
          const worldRight = (typeof target.rightX === "number") ? target.rightX : (target.x + 65);
          const worldTorsoY = (typeof target.torsoY === "number") ? target.torsoY : (target.y + 40);
          const sxLeft = rect.left + ((worldLeft - lastRoomCam.camX) / lastRoomCam.viewW) * rect.width;
          const sxRight = rect.left + ((worldRight - lastRoomCam.camX) / lastRoomCam.viewW) * rect.width;
          let syTorso = rect.top + (1 - (worldTorsoY - lastRoomCam.camY) / lastRoomCam.viewH) * rect.height;
          const panelEl = el("workspacePanel");
          const panelRect = panelEl ? panelEl.getBoundingClientRect() : null;
          const panelVisible = Boolean(
            panelRect && panelRect.width > 40 &&
            !document.documentElement.classList.contains("clean-ui") &&
            !(el("stageLayout") && el("stageLayout").classList.contains("panel-collapsed"))
          );
          const stageLeft = 20;
          const stageRight = panelVisible ? Math.max(320, panelRect.left - 16) : (window.innerWidth - 20);
          const spaceLeft = sxLeft - stageLeft;
          const spaceRight = stageRight - sxRight;
          let placeRight;
          if (isDuo && other) {
            const preferRight = target.x >= other.x;
            if (preferRight) {
              placeRight = (spaceRight >= 170) || (spaceRight >= spaceLeft);
              if (!placeRight) syTorso -= 44;
            } else {
              placeRight = (spaceLeft < 170) && (spaceRight > spaceLeft);
              if (placeRight) syTorso -= 44;
            }
          } else {
            placeRight = spaceRight >= spaceLeft;
          }
          const clampedLeft = Math.max(stageLeft, Math.min(stageRight, sxLeft - 12));
          const clampedRight = Math.max(stageLeft, Math.min(stageRight, sxRight + 12));
          return {
            mode: "classroom",
            tail: placeRight ? "left" : "right",
            x: placeRight ? clampedRight : clampedLeft,
            leftX: clampedLeft,
            rightX: clampedRight,
            y: Math.max(84, Math.min(window.innerHeight - 80, syTorso)),
          };
        }
      }
      return null;
    }

    document.addEventListener("visibilitychange", syncLoop);
    window.addEventListener("blur", () => { windowFocused = false; endPat(); endLook(); clearPendingHold(); syncLoop(); });
    window.addEventListener("focus", () => { windowFocused = true; syncLoop(); });
    window.addEventListener("resize", () => { if (ready && gl) renderFrame(0); applyBubbleConfig(); });

    function noteScroll() { scrollThrottleUntil = performance.now() + 140; }

    return {
      loadTheme, destroy, triggerReaction,
      handleStagePointerDown, handleStagePointerMove, handleStagePointerUp,
      handleKeyboardInteract, backToClassroom, replayTransition,
      setExpression, triggerTalk, triggerTestAnim,
      hasCloseAnim, applyClassroomIdle, onLayoutChange, pauseForStudio, resumeFromStudio, syncLoop,
      noteScroll, getStatus, getBubbleAnchor, updateHitboxOverlay, setStateListener: (fn) => { onStateChanged = fn; },
    };
  })();
)HTML";

  html += R"HTML(  function updateLiveToggleUi() {
    const sel = el("setLiveMode");
    if (sel) sel.value = state.liveMode || "off";
    if (!state.liveEnabled) updateLiveStatus("");
  }

  function clampPanelWidth(px) {
    const maxByStage = Math.max(420, Math.round(window.innerWidth - 366));
    const maxW = Math.max(420, Math.min(Math.round(window.innerWidth * 0.76), maxByStage));
    return Math.max(420, Math.min(maxW, Math.round(px)));
  }

  let uiTransitionTimer = 0;
  let uiTransitionUntil = 0;
  function beginUiTransition(ms = 320) {
    uiTransitionUntil = Math.max(uiTransitionUntil, performance.now() + ms);
    document.documentElement.classList.add("ui-transitioning");
    if (uiTransitionTimer) clearTimeout(uiTransitionTimer);
    uiTransitionTimer = setTimeout(() => {
      uiTransitionTimer = 0;
      document.documentElement.classList.remove("ui-transitioning");
    }, ms);
  }

  function applyPanelWidth(px, persist = false, boost = false) {
    if (px > 0) {
      const clamped = clampPanelWidth(px);
      state.panelWidthPx = clamped;
      stageLayout.style.setProperty("--panel-w", clamped + "px");
      if (persist) persistUiPref("shittim_panel_width", String(clamped), { debounceMs: 180 });
    } else {
      stageLayout.style.removeProperty("--panel-w");
    }
    ShittimSpine.onLayoutChange(boost ? { boost: true } : undefined);
  }

  function setPanelCollapsed(collapsed, animate = true) {
    const next = Boolean(collapsed);
    if (state.panelCollapsed === next) return;
    state.panelCollapsed = next;
    if (animate) beginUiTransition(320);
    stageLayout.classList.toggle("panel-collapsed", state.panelCollapsed);
    ShittimSpine.onLayoutChange({ animate });
  }

  if (state.panelWidthPx >= 420) applyPanelWidth(state.panelWidthPx, false);

  (() => {
    let dragging = false;
    panelResizer.addEventListener("pointerdown", (e) => {
      if (e.button !== 0 || window.innerWidth <= 960) return;
      dragging = true;
      panelResizer.classList.add("dragging");
      panelResizer.setPointerCapture(e.pointerId);
      document.body.style.cursor = "ew-resize";
      e.preventDefault();
    });
    panelResizer.addEventListener("pointermove", (e) => {
      if (!dragging) return;
      applyPanelWidth(window.innerWidth - e.clientX - 16, false, true);
    });
    const endDrag = (e) => {
      if (!dragging) return;
      dragging = false;
      panelResizer.classList.remove("dragging");
      document.body.style.cursor = "";
      if (state.panelWidthPx >= 420) persistUiPref("shittim_panel_width", String(state.panelWidthPx));
      try { panelResizer.releasePointerCapture(e.pointerId); } catch (_) {}
    };
    panelResizer.addEventListener("pointerup", endDrag);
    panelResizer.addEventListener("pointercancel", endDrag);
    window.addEventListener("resize", () => {
      if (state.panelWidthPx >= 420) applyPanelWidth(state.panelWidthPx, false);
    });
  })();

  el("btnCollapsePanel").addEventListener("pointerdown", (e) => e.stopPropagation());
  el("btnCollapsePanel").addEventListener("click", () => setPanelCollapsed(true));
  el("btnExpandPanel").addEventListener("click", () => setPanelCollapsed(false));

  function setLiveClassroom(modeOrBool, persist = true) {
    let mode = "off";
    if (modeOrBool === "always" || modeOrBool === "focus" || modeOrBool === "off") mode = modeOrBool;
    else if (modeOrBool === "on" || modeOrBool === true) mode = "focus";
    const wasEnabled = state.liveEnabled;
    state.liveMode = mode;
    state.liveEnabled = mode !== "off";
    if (persist) persistUiPref("shittim_live_classroom", mode);
    updateLiveToggleUi();
    if (state.liveEnabled) {
      if (!wasEnabled) ShittimSpine.loadTheme(state.theme);
      else ShittimSpine.syncLoop();
    } else {
      ShittimSpine.destroy();
    }
  }

  function applyTheme(themeName, persist = true) {
    state.theme = themeName === "plana" ? "plana" : "arona";
    document.documentElement.setAttribute("data-theme", state.theme);
    if (persist) persistUiPref("shittim_theme", state.theme);
    if (window.baTransition) window.baTransition.setTheme(state.theme);
    post({ type: "setUiTheme", theme: state.theme });
    document.querySelectorAll(".theme-btn[data-theme-pick]").forEach((b) => {
      b.classList.toggle("active", b.dataset.themePick === state.theme);
    });
    ShittimVoice.stop();
    setDefaultSpeech();
    if (typeof syncDevToolsUi === "function") syncDevToolsUi();
    if (state.liveEnabled) {
      ShittimSpine.loadTheme(state.theme);
    }
  }

)HTML";

  html += R"HTML(  function setDrawerOpen(open) {
    state.drawerOpen = Boolean(open);
    drawer.classList.toggle("closed", !state.drawerOpen);
    el("btnToggleInspector").classList.toggle("active-tool", state.drawerOpen);
  }
  setDrawerOpen(state.drawerOpen);

  function openModal(id) { el(id).classList.add("open"); }
  function closeModal(id) { el(id).classList.remove("open"); }
  function closeSettingsView() {
    workspacePanel.classList.remove("settings-active");
    const btn = el("btnSettings");
    if (btn) btn.classList.remove("on");
    dtOpen = false;
  }
  function closeAllModals() {
    document.querySelectorAll(".modal-backdrop.open").forEach((m) => m.classList.remove("open"));
    closeSettingsView();
  }
  document.querySelectorAll("[data-close]").forEach((btn) => {
    btn.addEventListener("click", () => closeModal(btn.dataset.close));
  });
  document.querySelectorAll(".modal-backdrop").forEach((bd) => {
    bd.addEventListener("click", (e) => { if (e.target === bd) closeModal(bd.id); });
  });

  function applyDensity(d, persist = true) {
    if (!DENS_MAP[d]) d = "md";
    state.density = d;
    if (persist) persistUiPref("ba_grid_dens", d);
    document.documentElement.style.setProperty("--card-min", DENS_MAP[d]);
    document.querySelectorAll(".dens-btn").forEach((b) => b.classList.toggle("active", b.dataset.dens === d));
    document.querySelectorAll("[data-chk]").forEach((s) => { s.textContent = s.dataset.chk === d ? "✓" : ""; });
  }
  applyDensity(state.density, false);

  function weColorToHex(s) {
    if (!s || typeof s !== "string") return "#ffffff";
    const parts = s.trim().split(/\s+/).map(Number);
    if (parts.length < 3 || parts.some((n) => Number.isNaN(n))) return "#ffffff";
    const toByte = (v) => Math.max(0, Math.min(255, Math.round(v * 255)));
    return "#" + [parts[0], parts[1], parts[2]].map((v) => toByte(v).toString(16).padStart(2, "0")).join("");
  }

  function hexToWeColor(hex) {
    const h = hex.replace("#", "");
    if (h.length !== 6) return "1 1 1";
    const r = parseInt(h.slice(0, 2), 16) / 255;
    const g = parseInt(h.slice(2, 4), 16) / 255;
    const b = parseInt(h.slice(4, 6), 16) / 255;
    return `${r.toFixed(3)} ${g.toFixed(3)} ${b.toFixed(3)}`;
  }

  function evalCondition(cond, props, effSubMode) {
    if (!cond) return true;
    for (const rawClause of String(cond).split("&&")) {
      const clause = rawClause.trim();
      if (!clause) continue;
      const m = clause.match(/^([A-Za-z0-9_]+)\.value\s*(==|!=)\s*(true|false|'[^']*'|"[^"]*"|-?\d+(?:\.\d+)?)$/);
      if (!m) continue;
      const key = m[1], op = m[2], rhs = m[3];
      let curVal;
      if (key === "subtitle_display_mode") {
        curVal = effSubMode || state.wallpaperSubMode || "bubble";
      } else {
        const p = props.find((x) => x.key === key);
        if (!p) continue;
        curVal = p.currentValue;
      }
      let eq;
      if (rhs === "true" || rhs === "false") {
        eq = Boolean(curVal) === (rhs === "true");
      } else if ((rhs.startsWith("'") && rhs.endsWith("'")) || (rhs.startsWith("\"") && rhs.endsWith("\""))) {
        eq = String(curVal ?? "") === rhs.slice(1, -1);
      } else {
        eq = Math.abs(Number(curVal) - Number(rhs)) < 1e-4;
      }
      if (!(op === "==" ? eq : !eq)) return false;
    }
    return true;
  }

  function isLiveChar(c) {
    if (!c || !state.wallpaper.running || !state.wallpaper.charDir) return false;
    const p = c.fullPath || c.dir || "";
    return p.toLowerCase() === String(state.wallpaper.charDir).toLowerCase();
  }

  function getFilteredChars() {
    const q = state.search.trim().toLowerCase();
    let list = state.chars.filter((c) => {
      if (state.filter === "workshop" && !c.workshopId) return false;
      if (state.filter === "live" && !isLiveChar(c)) return false;
      if (!q) return true;
      return c.title.toLowerCase().includes(q)
        || c.folderName.toLowerCase().includes(q)
        || (c.sid && c.sid.toLowerCase().includes(q))
        || (c.workshopId && c.workshopId.toLowerCase().includes(q));
    });
    list = list.slice();
    const pinCmp = (a, b) => {
      const pa = a.isBuiltInShittim ? 1 : 0;
      const pb = b.isBuiltInShittim ? 1 : 0;
      if (pa !== pb) return pb - pa;
      if (pa && pb) return (a.shittimTheme === "plana" ? 1 : 0) - (b.shittimTheme === "plana" ? 1 : 0);
      return 0;
    };
    if (state.sort === "title-desc") {
      list.sort((a, b) => pinCmp(a, b) || b.title.localeCompare(a.title));
    } else if (state.sort === "workshop") {
      list.sort((a, b) => pinCmp(a, b) || (b.workshopId ? 1 : 0) - (a.workshopId ? 1 : 0) || a.title.localeCompare(b.title));
    } else if (state.sort === "sid") {
      list.sort((a, b) => pinCmp(a, b) || (a.sid || "ZZZ").localeCompare(b.sid || "ZZZ") || a.title.localeCompare(b.title));
    } else {
      list.sort((a, b) => pinCmp(a, b) || a.title.localeCompare(b.title));
    }
    return list;
  }

  function renderTopWallpaperPill() {
    const wp = state.wallpaper;
    const pill = el("wpPill");
    pill.classList.toggle("active", !!wp.running);
    if (!wp.running) return;
    pill.classList.toggle("paused", !!wp.paused);
    el("wpDot").classList.toggle("paused", !!wp.paused);
    el("wpName").textContent = wp.title || "Desktop wallpaper";
    el("wpPauseBtn").textContent = wp.paused ? "Resume" : "Pause";
    el("wpMuteBtn").textContent = wp.muted ? "Unmute" : "Mute";
    el("wpFpsBtn").textContent = wp.fps > 0 ? `${wp.fps} FPS` : "Unlimited";
  }

  function hideCtxMenu() {
    ctxMenu.classList.remove("open");
    state.ctxIdx = -1;
  }

  function showCtxMenu(x, y, charObj) {
    state.ctxIdx = charObj.index;
    const live = isLiveChar(charObj);
    const isShittim = Boolean(charObj.isBuiltInShittim);
    ctxMenu.classList.toggle("ctx-shittim", isShittim);
    el("ctxToggleWpLabel").textContent = live ? "Stop wallpaper" : (isShittim ? "Set as wallpaper" : "Use as wallpaper");
    const openStudioLbl = el("ctxOpenStudioLabel");
    if (openStudioLbl) openStudioLbl.textContent = isShittim ? "Customize in Shittim DevTools" : "Preview & edit";
    ctxMenu.style.left = "0px";
    ctxMenu.style.top = "0px";
    ctxMenu.classList.add("open");
    const rect = ctxMenu.getBoundingClientRect();
    let left = x, top = y;
    if (left + rect.width > window.innerWidth - 8) left = Math.max(8, window.innerWidth - rect.width - 8);
    if (top + rect.height > window.innerHeight - 8) top = Math.max(8, window.innerHeight - rect.height - 8);
    ctxMenu.style.left = left + "px";
    ctxMenu.style.top = top + "px";
    ctxViewSub.classList.toggle("left", left + rect.width + 165 > window.innerWidth);
  }

  function openDeleteModalFor(idx) {
    const c = state.chars.find((x) => x.index === idx);
    if (!c) return;
    state.deleteIdx = idx;
    el("delSummary").textContent = state.isLinux
      ? `Move "${c.title}" to Trash?`
      : `Move "${c.title}" to the Recycle Bin?`;
    el("delPath").textContent = c.fullPath || "";
    el("delErr").textContent = "";
    openModal("deleteModal");
  }

  function applyWallpaperWithReaction(idx) {
    post({ type: "setWallpaper", index: idx });
  }

  let baTrBootCoverDone = Promise.resolve();
  let baTrRevealedBoot = false;
  (() => {
    const root = el("ba-transition-root");
    if (!root) return;
    const stage = el("ba-stage");
    const canvas = el("ba-canvas");
    const slitGlow = el("ba-slit-glow");
    const logoWrap = el("ba-logo-wrap");
    const haloGroup = el("ba-halo-group");
    const sGroup = el("ba-s-group");
    const haloAura = el("ba-halo-aura");
    const haloStop0 = el("ba-halo-stop-0");
    const haloStop1 = el("ba-halo-stop-1");
    const haloStop2 = el("ba-halo-stop-2");
    const sGlowFlood = el("ba-s-glow-flood");
    const ctx = canvas.getContext("2d", { alpha: true });
    const COVER_DURATION = 650;
    const REVEAL_DURATION = 620;
    const SHARD_CORNER_RADIUS = 0.04; // 0 = sharp, 0.04 = subtle rounded, 0.15-0.35 = very rounded
    const SCHALE_PIECES = [
      [[-31.75, -82.50], [31.75, -82.50], [46.24, -57.40], [-46.24, -57.40]],
      [[16.00, -54.80], [47.51, -54.80], [31.75, -27.50]],
      [[-15.88, -54.80], [15.24, -0.90], [-0.64, 26.60], [-31.75, -27.30]],
      [[16.52, 1.30], [47.63, 55.00], [31.75, 82.50], [-31.75, 82.50], [-47.63, 55.00], [-31.75, 27.50], [-15.88, 55.00], [15.88, 55.00], [0.64, 28.80]]
    ];
    const THEMES = {
      arona: {
        meshC0: [142, 212, 255], meshC1: [188, 230, 255], meshC2: [223, 244, 255],
        centerLift: 24, facetSpread: 7.5,
        centerGlowRgba0: "rgba(255, 255, 255, 0.34)", centerGlowRgba1: "rgba(218, 244, 255, 0.14)",
        bloomRgb: [236, 250, 255], haloAura: "#4eb8ff", haloStops: ["#76cdff", "#dff6ff", "#60c4ff"],
        sGlow: "#4eb8ff", ghostSFill: "rgba(110, 200, 255, 0.50)", ghostHaloStroke: "rgba(155, 224, 255, 0.44)",
        slitBg: "linear-gradient(180deg, rgba(142, 212, 255, 0.96) 0%, rgba(255, 255, 255, 1) 46%, rgba(235, 249, 255, 1) 54%, rgba(166, 227, 255, 0.96) 100%)",
        shardPalettes: {
          cool: { c0: [118, 200, 255], c1: [186, 232, 255] }, heroLight: { c0: [216, 242, 255], c1: [252, 255, 255] },
          pureWhite: { c0: [236, 250, 255], c1: [255, 255, 255] }, accentBig: { c0: [92, 192, 255], c1: [184, 234, 255] },
          accentSmall: { c0: [72, 184, 255], c1: [158, 224, 255] }, softMid: { c0: [158, 220, 255], c1: [220, 244, 255] },
          blushWhite: { c0: [232, 248, 255], c1: [255, 255, 255] }
        }
      },
      plana: {
        meshC0: [204, 206, 248], meshC1: [225, 217, 247], meshC2: [241, 220, 241],
        centerLift: 20, facetSpread: 6.5,
        centerGlowRgba0: "rgba(255, 246, 254, 0.34)", centerGlowRgba1: "rgba(247, 218, 240, 0.14)",
        bloomRgb: [252, 246, 255], haloAura: "#f7b7da", haloStops: ["#f9d4ec", "#ffeff9", "#f8cde8"],
        sGlow: "#f7b7da", ghostSFill: "rgba(240, 162, 194, 0.52)", ghostHaloStroke: "rgba(248, 196, 222, 0.42)",
        slitBg: "linear-gradient(180deg, rgba(217, 214, 250, 0.96) 0%, rgba(255, 255, 255, 1) 46%, rgba(255, 242, 250, 1) 54%, rgba(247, 214, 234, 0.96) 100%)",
        shardPalettes: {
          cool: { c0: [176, 192, 252], c1: [214, 220, 255] }, heroLight: { c0: [218, 212, 255], c1: [246, 242, 255] },
          pureWhite: { c0: [232, 234, 255], c1: [255, 255, 255] }, accentBig: { c0: [255, 164, 196], c1: [255, 216, 232] },
          accentSmall: { c0: [255, 152, 208], c1: [255, 210, 236] }, softMid: { c0: [208, 202, 252], c1: [238, 230, 255] },
          blushWhite: { c0: [255, 226, 240], c1: [255, 252, 255] }
        }
      }
    };
    let activeThemeName = state.theme === "plana" ? "plana" : "arona";
    let activeTheme = THEMES[activeThemeName];
    let trState = "idle", rafId = 0, phaseStartTime = 0, pendingResolve = null;
    let vw = 0, vh = 0, dpr = 1, meshTriangles = [], shards = [], sparks = [];
    const meshCacheCanvas = document.createElement("canvas");
    const meshCacheCtx = meshCacheCanvas.getContext("2d", { alpha: true });
    function createRng(seed) {
      let a = seed >>> 0;
      return () => { a |= 0; a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
    }
    const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
    const lerp = (a, b, t) => a + (b - a) * t;
    const smoothstep = (e0, e1, x) => { const t = clamp01((x - e0) / (e1 - e0)); return t * t * (3 - 2 * t); };
    const easeOutCubic = (t) => 1 - Math.pow(1 - t, 3);
    const easeOutQuart = (t) => 1 - Math.pow(1 - t, 4);
    const easeInCubic = (t) => t * t * t;
    const easeInQuad = (t) => t * t;
    const easeOutQuad = (t) => 1 - (1 - t) * (1 - t);
    const easeInOutCubic = (t) => (t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2);
    function sampleThemeMeshColor(nx, ny, th) {
      const d = clamp01(nx * 0.34 + ny * 0.66);
      let r, g, b;
      if (d < 0.5) { const t = d * 2; r = lerp(th.meshC0[0], th.meshC1[0], t); g = lerp(th.meshC0[1], th.meshC1[1], t); b = lerp(th.meshC0[2], th.meshC1[2], t); }
      else { const t = (d - 0.5) * 2; r = lerp(th.meshC1[0], th.meshC2[0], t); g = lerp(th.meshC1[1], th.meshC2[1], t); b = lerp(th.meshC1[2], th.meshC2[2], t); }
      const lift = Math.max(0, 1 - Math.hypot((nx - 0.5) * 1.35, (ny - 0.5) * 1.50)) * th.centerLift;
      return [Math.min(255, r + lift), Math.min(255, g + lift), Math.min(255, b + lift)];
    }
    function applyThemeVisuals() {
      const th = activeTheme;
      if (haloAura) haloAura.setAttribute("stroke", th.haloAura);
      if (haloStop0) haloStop0.setAttribute("stop-color", th.haloStops[0]);
      if (haloStop1) haloStop1.setAttribute("stop-color", th.haloStops[1]);
      if (haloStop2) haloStop2.setAttribute("stop-color", th.haloStops[2]);
      if (sGlowFlood) sGlowFlood.setAttribute("flood-color", th.sGlow);
      if (slitGlow) slitGlow.style.background = th.slitBg;
    }
)HTML";

  html += R"HTML(    function rebuildMeshCache() {
      if (!vw || !vh || !meshCacheCtx) return;
      meshCacheCanvas.width = Math.max(1, Math.round(vw * dpr));
      meshCacheCanvas.height = Math.max(1, Math.round(vh * dpr));
      meshCacheCtx.setTransform(dpr, 0, 0, dpr, 0, 0);
      meshCacheCtx.clearRect(0, 0, vw, vh);
      meshCacheCtx.lineJoin = "round";
      meshCacheCtx.lineWidth = 1.15;
      for (let i = 0; i < meshTriangles.length; i++) {
        const tri = meshTriangles[i];
        const fill = `rgb(${Math.min(255, Math.max(0, tri.r | 0))},${Math.min(255, Math.max(0, tri.g | 0))},${Math.min(255, Math.max(0, tri.b | 0))})`;
        meshCacheCtx.beginPath();
        meshCacheCtx.moveTo(tri.x0, tri.y0);
        meshCacheCtx.lineTo(tri.x1, tri.y1);
        meshCacheCtx.lineTo(tri.x2, tri.y2);
        meshCacheCtx.closePath();
        meshCacheCtx.fillStyle = fill;
        meshCacheCtx.fill();
        meshCacheCtx.strokeStyle = fill;
        meshCacheCtx.stroke();
      }
      const rad = Math.max(vw, vh) * 0.48;
      const glow = meshCacheCtx.createRadialGradient(vw * 0.5, vh * 0.5, 0, vw * 0.5, vh * 0.5, rad);
      glow.addColorStop(0, activeTheme.centerGlowRgba0);
      glow.addColorStop(0.55, activeTheme.centerGlowRgba1);
      glow.addColorStop(1, "rgba(255, 255, 255, 0)");
      meshCacheCtx.fillStyle = glow;
      meshCacheCtx.fillRect(0, 0, vw, vh);
    }
    function recolorMesh() {
      const th = activeTheme;
      for (let i = 0; i < meshTriangles.length; i++) {
        const tri = meshTriangles[i], [br, bg, bb] = sampleThemeMeshColor(tri.nx, tri.ny, th), delta = tri.deltaSeed * th.facetSpread;
        tri.r = Math.max(0, Math.min(255, br + delta)); tri.g = Math.max(0, Math.min(255, bg + delta)); tri.b = Math.max(0, Math.min(255, bb + delta));
      }
      rebuildMeshCache();
    }
    function buildMesh() {
      const rng = createRng(20261222), side = Math.max(185, Math.min(360, vh / 2.75)), rowH = side * 0.8660254;
      const cols = Math.ceil(vw / side) + 2, rows = Math.ceil(vh / rowH) + 2, grid = [];
      for (let r = 0; r <= rows; r++) {
        const pts = [], shift = (r & 1) ? side * 0.5 : 0, y = -rowH * 0.45 + r * rowH;
        for (let c = 0; c <= cols; c++) pts.push({ x: -side + c * side + shift, y });
        grid.push(pts);
      }
      const tris = [];
      for (let r = 0; r < rows; r++) {
        const rowA = grid[r], rowB = grid[r + 1], odd = (r & 1) !== 0;
        for (let c = 0; c < cols; c++) {
          const a = rowA[c], b = rowA[c + 1], d = rowB[c], e = rowB[c + 1];
          const pair = odd ? [[a, e, d], [a, b, e]] : [[a, b, d], [b, e, d]];
          for (let i = 0; i < 2; i++) {
            const [p0, p1, p2] = pair[i];
            tris.push({ x0: p0.x, y0: p0.y, x1: p1.x, y1: p1.y, x2: p2.x, y2: p2.y, nx: ((p0.x + p1.x + p2.x) / 3) / Math.max(1, vw), ny: ((p0.y + p1.y + p2.y) / 3) / Math.max(1, vh), deltaSeed: rng() - 0.48, phase: rng() * Math.PI * 2, r: 0, g: 0, b: 0 });
          }
        }
      }
      meshTriangles = tris; recolorMesh();
    }
)HTML";
  html += R"HTML(    function buildShards() {
      const unitH = vh, spec = [
        { sx: -0.14, sy: 0.24, ex: 0.160, ey: 0.330, r: 0.265, rotS: -0.34, rotE: -0.09, spin: 0.14, delay: 0.00, alpha: 0.68, palKey: "cool" },
        { sx: 0.26, sy: -0.22, ex: 0.332, ey: 0.085, r: 0.165, rotS: 3.24, rotE: 2.92, spin: -0.16, delay: 0.01, alpha: 0.64, palKey: "cool" },
        { sx: 0.58, sy: -0.22, ex: 0.552, ey: 0.068, r: 0.160, rotS: 2.82, rotE: 3.12, spin: 0.14, delay: 0.01, alpha: 0.80, palKey: "pureWhite" },
        { sx: 0.86, sy: -0.20, ex: 0.635, ey: 0.235, r: 0.258, rotS: 2.48, rotE: 1.66, spin: -0.18, delay: 0.00, alpha: 0.78, palKey: "accentBig" },
        { sx: 1.10, sy: -0.12, ex: 0.818, ey: 0.165, r: 0.238, rotS: 2.52, rotE: 2.86, spin: 0.14, delay: 0.02, alpha: 0.58, palKey: "cool" },
        { sx: 1.08, sy: 0.56, ex: 0.600, ey: 0.462, r: 0.142, rotS: 3.28, rotE: 2.90, spin: -0.18, delay: 0.03, alpha: 0.74, palKey: "softMid" },
        { sx: 0.86, sy: 1.10, ex: 0.528, ey: 0.668, r: 0.112, rotS: 1.24, rotE: 1.62, spin: 0.20, delay: 0.02, alpha: 0.84, palKey: "accentSmall" },
        { sx: -0.10, sy: 1.06, ex: 0.312, ey: 0.630, r: 0.335, rotS: 3.60, rotE: 3.26, spin: -0.14, delay: 0.00, alpha: 0.80, palKey: "heroLight" },
        { sx: -0.12, sy: 1.14, ex: 0.162, ey: 0.845, r: 0.195, rotS: 2.54, rotE: 2.88, spin: 0.14, delay: 0.02, alpha: 0.82, palKey: "blushWhite" },
        { sx: 0.42, sy: 1.20, ex: 0.402, ey: 0.895, r: 0.205, rotS: 0.14, rotE: 0.42, spin: 0.16, delay: 0.03, alpha: 0.68, palKey: "softMid" },
        { sx: 0.74, sy: 1.22, ex: 0.702, ey: 0.915, r: 0.215, rotS: -0.02, rotE: -0.28, spin: -0.14, delay: 0.03, alpha: 0.82, palKey: "blushWhite" },
        { sx: 1.14, sy: 1.18, ex: 0.955, ey: 0.985, r: 0.140, rotS: -0.72, rotE: -0.44, spin: 0.16, delay: 0.05, alpha: 0.52, palKey: "blushWhite" }
      ];
      shards = spec.map((it) => {
        const rad = it.r * unitH;
        const verts = [[Math.cos(-Math.PI / 2) * rad, Math.sin(-Math.PI / 2) * rad], [Math.cos(-Math.PI / 2 + (Math.PI * 2) / 3) * rad, Math.sin(-Math.PI / 2 + (Math.PI * 2) / 3) * rad], [Math.cos(-Math.PI / 2 + (Math.PI * 4) / 3) * rad, Math.sin(-Math.PI / 2 + (Math.PI * 4) / 3) * rad]];
        return { startX: it.sx * vw, startY: it.sy * vh, endX: it.ex * vw, endY: it.ey * vh, rotStart: it.rotS, rotEnd: it.rotE, surgeSpin: it.spin, delay: it.delay, maxAlpha: it.alpha, palKey: it.palKey, radius: rad, verts, path: buildRoundedTrianglePath(verts, SHARD_CORNER_RADIUS), grad: null };
      });
      recolorShards();
      sparks = [
        { type: "tri", nx: 0.20, ny: 0.19, size: 0.021, alpha: 0.95, delay: 0.02 }, { type: "cross", nx: 0.40, ny: 0.19, size: 0.015, alpha: 0.92, delay: 0.02 },
        { type: "circle", nx: 0.60, ny: 0.19, size: 0.018, alpha: 0.88, delay: 0.03 }, { type: "cross", nx: 0.20, ny: 0.47, size: 0.015, alpha: 0.92, delay: 0.03 },
        { type: "tri", nx: 0.40, ny: 0.47, size: 0.019, alpha: 0.95, delay: 0.01 }, { type: "plus", nx: 0.60, ny: 0.47, size: 0.019, alpha: 0.95, delay: 0.01 },
        { type: "plus", nx: 0.40, ny: 0.77, size: 0.020, alpha: 0.92, delay: 0.02 }, { type: "cross", nx: 0.60, ny: 0.77, size: 0.016, alpha: 0.90, delay: 0.03 },
        { type: "tri", nx: 0.74, ny: 0.52, size: 0.015, alpha: 0.36, delay: 0.04 }, { type: "tri", nx: 0.69, ny: 0.69, size: 0.014, alpha: 0.32, delay: 0.04 }
      ];
    }
    function resizeCanvas() {
      const nw = window.innerWidth, nh = window.innerHeight;
      if (!nw || !nh) return;
      vw = nw; vh = nh; dpr = Math.min(window.devicePixelRatio || 1, 2);
      canvas.width = Math.max(1, Math.round(vw * dpr)); canvas.height = Math.max(1, Math.round(vh * dpr));
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0); buildMesh(); buildShards();
      if (trState === "hold" || trState === "revealing") { ctx.clearRect(0, 0, vw, vh); renderMesh(1); }
    }
    function renderCoverGhostLogo(progress) {
      const alpha = smoothstep(0.02, 0.14, progress) * (1 - smoothstep(0.30, 0.54, progress));
      if (alpha <= 0.004) return;
      const sf = (Math.min(vh * 0.47, vw * 0.64) / 240) * lerp(1.06, 0.98, easeOutCubic(clamp01(progress / 0.54)));
      ctx.save(); ctx.globalCompositeOperation = "source-over"; ctx.globalAlpha = alpha; ctx.translate(vw * 0.5, vh * 0.5); ctx.scale(sf, sf);
      ctx.beginPath(); ctx.arc(0, 0, 106, 0, Math.PI * 2); ctx.strokeStyle = activeTheme.ghostHaloStroke; ctx.lineWidth = 11; ctx.stroke();
      ctx.fillStyle = activeTheme.ghostSFill;
      for (let p = 0; p < SCHALE_PIECES.length; p++) { const poly = SCHALE_PIECES[p]; ctx.beginPath(); ctx.moveTo(poly[0][0], poly[0][1]); for (let i = 1; i < poly.length; i++) ctx.lineTo(poly[i][0], poly[i][1]); ctx.closePath(); ctx.fill(); }
      ctx.restore();
    }
    function renderMesh(alpha) {
      if (alpha <= 0.001 || !meshCacheCanvas.width) return;
      ctx.save(); ctx.globalCompositeOperation = "source-over"; ctx.globalAlpha = alpha;
      ctx.drawImage(meshCacheCanvas, 0, 0, vw, vh); ctx.restore();
    }
    function buildRoundedTrianglePath(verts, cornerRatio) {
      const path = new Path2D();
      const r = Math.max(0, Math.min(0.45, Number(cornerRatio) || 0));
      if (r <= 0.0001) {
        path.moveTo(verts[0][0], verts[0][1]);
        path.lineTo(verts[1][0], verts[1][1]);
        path.lineTo(verts[2][0], verts[2][1]);
        path.closePath();
        return path;
      }
      for (let k = 0; k < 3; k++) {
        const prev = verts[(k + 2) % 3], curr = verts[k], next = verts[(k + 1) % 3];
        const dx1 = prev[0] - curr[0], dy1 = prev[1] - curr[1], len1 = Math.hypot(dx1, dy1) || 1;
        const dx2 = next[0] - curr[0], dy2 = next[1] - curr[1], len2 = Math.hypot(dx2, dy2) || 1;
        const d = Math.min(len1, len2) * r;
        const p1x = curr[0] + (dx1 / len1) * d, p1y = curr[1] + (dy1 / len1) * d;
        const p2x = curr[0] + (dx2 / len2) * d, p2y = curr[1] + (dy2 / len2) * d;
        if (k === 0) path.moveTo(p1x, p1y); else path.lineTo(p1x, p1y);
        path.quadraticCurveTo(curr[0], curr[1], p2x, p2y);
      }
      path.closePath();
      return path;
    }
    function recolorShards() {
      const palettes = activeTheme.shardPalettes;
      for (let i = 0; i < shards.length; i++) {
        const s = shards[i], pal = palettes[s.palKey];
        const grad = ctx.createLinearGradient(-s.radius * 0.85, -s.radius * 0.85, s.radius * 0.85, s.radius * 0.85);
        grad.addColorStop(0, `rgba(${pal.c0[0]},${pal.c0[1]},${pal.c0[2]},0.94)`);
        grad.addColorStop(0.62, `rgba(${pal.c1[0]},${pal.c1[1]},${pal.c1[2]},0.88)`);
        grad.addColorStop(1, "rgba(255,255,255,0.82)");
        s.grad = grad;
      }
    }
    function renderShards(progress) {
      const globalExit = 1 - smoothstep(0.82, 1.0, progress);
      if (globalExit <= 0.001) return;
      const cx = vw * 0.5, cy = vh * 0.5, surgeE = easeInCubic(clamp01((progress - 0.62) / 0.34));
      ctx.save(); ctx.globalCompositeOperation = "lighter";
      for (let i = 0; i < shards.length; i++) {
        const s = shards[i], flyT = clamp01((progress - s.delay) / 0.8);
        if (flyT <= 0.001) continue;
        const flyE = easeOutQuart(flyT), alpha = s.maxAlpha * smoothstep(0.0, 0.16, flyT) * globalExit;
        if (alpha <= 0.004) continue;
        const sc = lerp(0.74, 1.0, easeOutCubic(flyT)) + surgeE * 3.85;
        ctx.save(); ctx.translate(lerp(lerp(s.startX, s.endX, flyE), cx, surgeE * 0.16), lerp(lerp(s.startY, s.endY, flyE), cy, surgeE * 0.16));
        ctx.rotate(lerp(s.rotStart, s.rotEnd, flyE) + surgeE * s.surgeSpin); ctx.scale(sc, sc); ctx.globalAlpha = alpha;
        ctx.fillStyle = s.grad; ctx.fill(s.path); ctx.restore();
      }
      const bloomEnv = Math.sin(clamp01((progress - 0.68) / 0.30) * Math.PI);
      if (bloomEnv > 0.005) { const [br, bg, bb] = activeTheme.bloomRgb; ctx.globalCompositeOperation = "source-over"; ctx.globalAlpha = bloomEnv * 0.38; ctx.fillStyle = `rgb(${br},${bg},${bb})`; ctx.fillRect(0, 0, vw, vh); }
      ctx.restore();
    }
    function renderSparks(progress) {
      if (progress <= 0.02 || progress >= 0.48) return;
      const minDim = Math.min(vw, vh);
      ctx.save(); ctx.globalCompositeOperation = "source-over"; ctx.strokeStyle = "#ffffff"; ctx.lineWidth = Math.max(1.8, minDim * 0.0028); ctx.lineCap = "round"; ctx.lineJoin = "round";
      for (let i = 0; i < sparks.length; i++) {
        const sp = sparks[i], u = clamp01((progress - sp.delay) / 0.40);
        if (u <= 0 || u >= 1) continue;
        const sz = Math.max(6, sp.size * minDim * lerp(0.92, 1.04, easeOutCubic(u)));
        ctx.save(); ctx.globalAlpha = Math.sin(u * Math.PI) * sp.alpha; ctx.translate(sp.nx * vw, sp.ny * vh);
        if (sp.type === "cross") ctx.rotate(Math.PI / 4);
        ctx.beginPath();
        if (sp.type === "circle") ctx.arc(0, 0, sz, 0, Math.PI * 2);
        else if (sp.type === "plus" || sp.type === "cross") { ctx.moveTo(-sz, 0); ctx.lineTo(sz, 0); ctx.moveTo(0, -sz); ctx.lineTo(0, sz); }
        else { for (let k = 0; k < 3; k++) { const a = (k * Math.PI * 2) / 3 - Math.PI / 2; if (k === 0) ctx.moveTo(Math.cos(a) * sz * 1.15, Math.sin(a) * sz * 1.15); else ctx.lineTo(Math.cos(a) * sz * 1.15, Math.sin(a) * sz * 1.15); } ctx.closePath(); }
        ctx.stroke(); ctx.restore();
      }
      ctx.restore();
    }
)HTML";
  html += R"HTML(    function stopLoop() { if (rafId) { cancelAnimationFrame(rafId); rafId = 0; } }
    function resolvePending() { if (pendingResolve) { const fn = pendingResolve; pendingResolve = null; fn(); } }
    function resetStage() { stage.style.transform = "scale3d(1, 1, 1)"; stage.style.opacity = "1"; slitGlow.style.opacity = "0"; }
    function setLogoHoldAppearance() { logoWrap.style.opacity = "1"; logoWrap.style.transform = "scale3d(1, 1, 1)"; haloGroup.setAttribute("opacity", "1"); sGroup.setAttribute("opacity", "1"); }
    function enterHold() { stopLoop(); trState = "hold"; root.classList.add("ba-active"); resetStage(); setLogoHoldAppearance(); ctx.clearRect(0, 0, vw, vh); renderMesh(1); if (!REDUCED_MOTION && !document.hidden) rafId = requestAnimationFrame(tick); }
    function finishReveal() { stopLoop(); ctx.clearRect(0, 0, vw, vh); resetStage(); logoWrap.style.opacity = "0"; logoWrap.style.transform = "scale3d(1, 1, 1)"; haloGroup.setAttribute("opacity", "0"); sGroup.setAttribute("opacity", "0"); root.classList.remove("ba-active"); trState = "idle"; }
    function tick(now) {
      if (trState === "idle" || document.hidden) { rafId = 0; return; }
      if (trState === "covering") {
        if (!phaseStartTime) phaseStartTime = now;
        const p = clamp01((now - phaseStartTime) / COVER_DURATION);
        ctx.clearRect(0, 0, vw, vh); renderCoverGhostLogo(p);
        const meshAlpha = smoothstep(0.72, 0.91, p); if (meshAlpha > 0) renderMesh(meshAlpha);
        renderShards(p); renderSparks(p);
        const holdLogoAlpha = smoothstep(0.76, 0.96, p);
        if (holdLogoAlpha > 0.002) { const ls = lerp(1.06, 1.0, easeOutCubic(holdLogoAlpha)); logoWrap.style.opacity = holdLogoAlpha.toFixed(4); logoWrap.style.transform = `scale3d(${ls.toFixed(4)}, ${ls.toFixed(4)}, 1)`; sGroup.setAttribute("opacity", "1"); haloGroup.setAttribute("opacity", "1"); }
        else logoWrap.style.opacity = "0";
        if (p >= 1) { enterHold(); resolvePending(); return; }
      } else if (trState === "hold") {
        const br = 1 + Math.sin(now * 0.002) * 0.003; logoWrap.style.opacity = "1"; logoWrap.style.transform = `scale3d(${br.toFixed(4)}, ${br.toFixed(4)}, 1)`;
      } else if (trState === "revealing") {
        if (!phaseStartTime) phaseStartTime = now;
        const elapsed = now - phaseStartTime, p = clamp01(elapsed / REVEAL_DURATION);
        const squashU = clamp01(elapsed / 155), squashTail = clamp01((elapsed - 155) / 185);
        const localLogoScaleY = lerp(1.0, 0.50, easeInCubic(squashU)) * lerp(1.0, 0.54, easeOutQuad(squashTail));
        const localLogoScaleX = lerp(1.0, 1.14, easeOutQuad(squashU));
        const stageV = clamp01((elapsed - 155) / 415);
        let stageScaleY = 1;
        if (stageV > 0) { stageScaleY = stageV < 0.62 ? lerp(1.0, 0.12, easeInOutCubic(stageV / 0.62)) : lerp(0.12, 0.004, easeInQuad((stageV - 0.62) / 0.38)); }
        if (elapsed > 570) { const tail = clamp01((elapsed - 570) / 50); stageScaleY = lerp(0.004, 0.0005, easeInQuad(tail)); }
        const tailFade = 1 - smoothstep(REVEAL_DURATION - 180, REVEAL_DURATION, elapsed);
        logoWrap.style.opacity = (1 - smoothstep(0.36, 0.58, stageV)).toFixed(4);
        logoWrap.style.transform = `scale3d(${localLogoScaleX.toFixed(4)}, ${localLogoScaleY.toFixed(4)}, 1)`;
        slitGlow.style.opacity = (smoothstep(0.28, 0.72, stageV) * 0.92 * tailFade).toFixed(4);
        stage.style.transform = `scale3d(1, ${stageScaleY.toFixed(5)}, 1)`;
        stage.style.opacity = Math.max(0, tailFade).toFixed(4);
        if (p >= 1) { finishReveal(); resolvePending(); return; }
      }
      rafId = requestAnimationFrame(tick);
    }
    window.baTransition = {
      setTheme(next) {
        const key = next === "plana" ? "plana" : "arona";
        activeThemeName = key; activeTheme = THEMES[key]; applyThemeVisuals(); recolorMesh(); recolorShards();
        if (trState === "hold" || trState === "revealing") { ctx.clearRect(0, 0, vw, vh); renderMesh(1); }
      },
      cover() {
        stopLoop(); resolvePending(); if (!vw || !vh) resizeCanvas();
        root.classList.add("ba-active"); resetStage(); logoWrap.style.opacity = "0"; logoWrap.style.transform = "scale3d(1.06, 1.06, 1)";
        haloGroup.setAttribute("opacity", "0"); sGroup.setAttribute("opacity", "0");
        ctx.clearRect(0, 0, vw, vh); phaseStartTime = 0; trState = "covering";
        return new Promise((r) => { pendingResolve = r; rafId = requestAnimationFrame(tick); });
      },
      hold() { resolvePending(); if (!vw || !vh) resizeCanvas(); enterHold(); return Promise.resolve(); },
      hide() { resolvePending(); finishReveal(); },
      reveal() {
        if (trState === "idle") return Promise.resolve();
        if (REDUCED_MOTION) { resolvePending(); finishReveal(); return Promise.resolve(); }
        stopLoop(); resolvePending(); if (!vw || !vh) resizeCanvas();
        root.classList.add("ba-active"); resetStage(); ctx.clearRect(0, 0, vw, vh); renderMesh(1); setLogoHoldAppearance();
        phaseStartTime = 0; trState = "revealing";
        return new Promise((r) => { pendingResolve = r; rafId = requestAnimationFrame(tick); });
      }
    };
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) { stopLoop(); }
      else if (trState !== "idle" && !REDUCED_MOTION && !rafId) { rafId = requestAnimationFrame(tick); }
    });
    applyThemeVisuals();
    window.addEventListener("resize", resizeCanvas, { passive: true });
    resizeCanvas();
    baTrBootCoverDone = REDUCED_MOTION ? window.baTransition.hold() : window.baTransition.cover();
  })();

  function baTransitionHold(th) {
    if (!window.baTransition) return;
    if (th) window.baTransition.setTheme(th);
    window.baTransition.hold();
  }
  function baTransitionCover(onCovered) {
    if (!window.baTransition || REDUCED_MOTION) { if (onCovered) onCovered(); return; }
    window.baTransition.setTheme(state.theme);
    window.baTransition.cover().then(() => { if (onCovered) onCovered(); });
  }
  function baTransitionReveal(th) {
    if (!window.baTransition) return;
    if (th) window.baTransition.setTheme(th);
    if (REDUCED_MOTION) { window.baTransition.hide(); return; }
    window.baTransition.reveal();
  }

  function openShittimDevToolsForTheme(themeName) {
    const target = themeName === "plana" ? "plana" : "arona";
    if (state.theme !== target) applyTheme(target, true);
    openSettingsModal("devtools");
  }

  function launchStudioFor(idx) {
    if (idx < 0) return;
    const c = state.chars.find((x) => x.index === idx);
    if (c && c.isBuiltInShittim) {
      openShittimDevToolsForTheme(c.shittimTheme);
      return;
    }
    ShittimSpine.pauseForStudio();
    baTransitionCover(() => {
      post({ type: "openStudio", index: idx });
    });
  }
)HTML";

  html += R"HTML(
  const GIF_STATIC_CACHE_MAX = 96;
  const gifStaticCache = new Map();
  let gifCacheRev = -1;
  let gifObserver = null;

  function clearGifStaticCache() {
    for (const url of gifStaticCache.values()) {
      try { URL.revokeObjectURL(url); } catch (_) {}
    }
    gifStaticCache.clear();
  }

  function freezeOffscreenGif(img) {
    if (performance.now() < uiTransitionUntil) return;
    const key = img.dataset.gifKey;
    const gifSrc = img.dataset.gifSrc;
    if (!key || !gifSrc || img.dataset.inView !== "0") return;
    const cached = gifStaticCache.get(key);
    if (cached) {
      if (img.getAttribute("src") !== cached) img.src = cached;
      return;
    }
    if (!img.complete || !img.naturalWidth || img.dataset.capturing === "1" || img.getAttribute("src") !== gifSrc) return;
    img.dataset.capturing = "1";
    try {
      const nw = img.naturalWidth;
      const nh = img.naturalHeight || nw;
      const scale = Math.min(1, 256 / Math.max(nw, nh));
      const cw = Math.max(1, Math.round(nw * scale));
      const ch = Math.max(1, Math.round(nh * scale));
      const c = document.createElement("canvas");
      c.width = cw;
      c.height = ch;
      const ctx = c.getContext("2d");
      if (!ctx) { delete img.dataset.capturing; return; }
      ctx.drawImage(img, 0, 0, cw, ch);
      c.toBlob((blob) => {
        delete img.dataset.capturing;
        if (!blob) return;
        let url = gifStaticCache.get(key);
        if (!url) {
          if (gifStaticCache.size >= GIF_STATIC_CACHE_MAX) {
            const oldestKey = gifStaticCache.keys().next().value;
            const oldestUrl = gifStaticCache.get(oldestKey);
            gifStaticCache.delete(oldestKey);
            try { URL.revokeObjectURL(oldestUrl); } catch (_) {}
          }
          url = URL.createObjectURL(blob);
          gifStaticCache.set(key, url);
        }
        if (img.isConnected && img.dataset.inView === "0" && img.getAttribute("src") !== url) {
          img.src = url;
        }
      }, "image/webp", 0.82);
    } catch (_) {
      delete img.dataset.capturing;
    }
  }

  function renderGrid() {
    if (gifObserver) { gifObserver.disconnect(); gifObserver = null; }
    if (gifCacheRev !== state.thumbRev) {
      clearGifStaticCache();
      gifCacheRev = state.thumbRev;
    }
    const list = getFilteredChars();
    if (countPill) {
      countPill.textContent = list.length === state.chars.length
        ? `${state.chars.length}`
        : `${list.length} / ${state.chars.length}`;
    }

    grid.innerHTML = "";
    if (!list.length) {
      const unconfigured = !state.weMyProjectsDir && !state.weWorkshopDir && !state.chars.length;
      grid.innerHTML = unconfigured
        ? `<div class="empty-state">
            <h3>No library folders configured</h3>
            <div>Set your Projects or Steam Workshop folder in Settings to load lobbies.</div>
            <div style="margin-top:10px;"><button type="button" class="btn-ba" id="emptyOpenSettings"><span>Open Settings</span></button></div>
          </div>`
        : `<div class="empty-state">
            <h3>No lobbies found</h3>
            <div>Clear your search or filter, or select Import character to add one.</div>
          </div>`;
      el("emptyOpenSettings")?.addEventListener("click", () => openSettingsView("general"));
      return;
    }

    const frag = document.createDocumentFragment();
    const gifImgs = [];
    for (const c of list) {
      const card = document.createElement("div");
      card.className = "card" + (c.index === state.selectedIndex ? " selected" : "");
      card.dataset.index = c.index;
      card.title = `${c.title} (${c.folderName})`;

      const live = isLiveChar(c);
      const thumbUrl = `https://ba-studio.local/__thumb/${c.index}?v=${state.thumbRev}`;
      const isGif = Boolean(c.hasPreview && c.previewIsGif);
      card.innerHTML = `
        <div class="thumb-fallback"${c.hasPreview ? ' style="display:none"' : ""}>${NO_IMG_SVG}</div>
        ${c.hasPreview ? `<img src="${thumbUrl}" loading="lazy" decoding="async" alt="" onerror="this.previousElementSibling.style.display='flex';this.remove()">` : ""}
        ${live ? `<span class="badge-live">Live</span>` : ""}
        ${c.isBuiltInShittim ? `<span class="badge-builtin${c.shittimTheme === "plana" ? " plana" : ""}">Built-in &middot; ${c.shittimTheme === "plana" ? "Plana" : "Arona"}</span>` : ""}
        <div class="card-caption">${esc(c.title)}</div>
      `;
      if (isGif) {
        const img = card.querySelector("img");
        if (img) {
          img.dataset.gifSrc = thumbUrl;
          img.dataset.gifKey = c.fullPath || c.folderName || String(c.index);
          img.addEventListener("load", () => freezeOffscreenGif(img));
          gifImgs.push(img);
        }
      }

      card.addEventListener("click", () => {
        hideCtxMenu();
        const changed = state.selectedIndex !== c.index;
        state.selectedIndex = c.index;
        if (changed) {
          renderGrid();
          renderSelectedHero();
          post({ type: "selectChar", index: c.index });
        }
        if (!isLiveChar(c)) applyWallpaperWithReaction(c.index);
      });

      card.addEventListener("dblclick", () => {
        hideCtxMenu();
        state.selectedIndex = c.index;
        launchStudioFor(c.index);
      });

      card.addEventListener("contextmenu", (e) => {
        e.preventDefault();
        e.stopPropagation();
        if (state.selectedIndex !== c.index) {
          state.selectedIndex = c.index;
          renderGrid();
          renderSelectedHero();
          post({ type: "selectChar", index: c.index });
        }
        showCtxMenu(e.clientX, e.clientY, c);
      });

      frag.appendChild(card);
    }
    grid.appendChild(frag);

    if (gifImgs.length && typeof IntersectionObserver === "function") {
      const gridPane = el("gridPane");
      gifObserver = new IntersectionObserver((entries) => {
        if (performance.now() < uiTransitionUntil) return;
        for (const entry of entries) {
          const img = entry.target;
          if (!img.isConnected) continue;
          const gifSrc = img.dataset.gifSrc;
          if (!gifSrc) continue;
          if (entry.isIntersecting) {
            img.dataset.inView = "1";
            if (img.getAttribute("src") !== gifSrc) img.src = gifSrc;
          } else {
            img.dataset.inView = "0";
            freezeOffscreenGif(img);
          }
        }
      }, { root: gridPane || null, rootMargin: "220px 0px" });
      for (const img of gifImgs) gifObserver.observe(img);
    }
  }

  function renderSelectedHero() {
    const c = state.chars.find((x) => x.index === state.selectedIndex);
    const empty = el("heroEmpty");
    const body = el("heroBody");
    if (!c) {
      empty.style.display = "block";
      body.style.display = "none";
      return;
    }
    empty.style.display = "none";
    body.style.display = "flex";

    const thumbUrl = `https://ba-studio.local/__thumb/${c.index}?v=${state.thumbRev}`;
    el("heroPreview").innerHTML = `
      <div class="thumb-fallback"${c.hasPreview ? ' style="display:none"' : ""}>${NO_IMG_SVG}</div>
      ${c.hasPreview ? `<img src="${thumbUrl}" alt="" onerror="this.previousElementSibling.style.display='flex';this.remove()">` : ""}
    `;
    el("heroTitle").textContent = c.title;

    const wpBtn = el("btnWallpaper");
    const live = isLiveChar(c);
    const isShittim = Boolean(c.isBuiltInShittim);
    wpBtn.classList.toggle("live-stop", live);
    wpBtn.querySelector("span").textContent = live ? "Stop wallpaper" : (isShittim ? "Set as wallpaper" : "Use as wallpaper");
    const studioBtn = el("btnStudio");
    if (studioBtn) {
      studioBtn.textContent = isShittim ? "Customize in Shittim DevTools" : "Preview & edit";
    }
    if (isShittim) {
      renderProperties();
    }
  }

  const KEEP_ACRONYMS = new Set(["FPS", "BGM", "URP", "WE", "BA", "SID", "GPU", "RGB", "HDR", "UI"]);
  function cleanSectionLabel(raw) {
    const stripped = String(raw || "").replace(/<[^>]*>/g, "").replace(/^[\s─━═—–\-=]+|[\s─━═—–\-=]+$/g, "").trim();
    if (!stripped) return "";
    if (/^note:/i.test(stripped)) return stripped;
    return stripped.split(/\s+/).map((w, idx) => {
      const upper = w.toUpperCase();
      if (KEEP_ACRONYMS.has(upper)) return upper;
      if (idx === 0) return w.charAt(0).toUpperCase() + w.slice(1).toLowerCase();
      return w.toLowerCase();
    }).join(" ");
  }

)HTML";

  html += R"HTML(  const STUDIO_BUBBLE_OVERRIDE_KEYS = new Set([
    "subtitle_display_mode", "bubble_tail", "bubble_offset_x", "bubble_offset_y"
  ]);
  const MEMORIAL_ONLY_SUB_KEYS = new Set([
    "subtitle_size", "subtitle_color", "subtitle_pos_x", "subtitle_pos_y"
  ]);

  function getPropValue(key, fallback) {
    const p = (state.props || []).find((x) => x.key === key);
    return p && p.currentValue !== undefined ? p.currentValue : fallback;
  }

  function setLocalPropValue(key, val, markOverridden = false) {
    if (!Array.isArray(state.props)) return;
    const p = state.props.find((x) => x.key === key);
    if (p) {
      p.currentValue = val;
      if (markOverridden) p.overridden = true;
    } else {
      state.props.push({
        key,
        type: typeof val === "number" ? "slider" : "combo",
        currentValue: val,
        defaultValue: val,
        overridden: Boolean(markOverridden)
      });
    }
  }

  function appendSubtitleStyleControls(list, effSubMode) {
    const styleRow = document.createElement("div");
    styleRow.className = "prop-row";
    styleRow.innerHTML = `
      <span class="prop-label">Subtitle Style</span>
      <select class="sel" id="propSubtitleDisplayMode" style="width:100%;">
        <option value="bubble"${effSubMode === "bubble" ? " selected" : ""}>Speech Bubble</option>
        <option value="memorial"${effSubMode === "memorial" ? " selected" : ""}>Memorial Lobby (Bottom)</option>
      </select>
    `;
    const styleSel = styleRow.querySelector("select");
    styleSel.addEventListener("change", () => {
      const next = styleSel.value === "memorial" ? "memorial" : "bubble";
      setLocalPropValue("subtitle_display_mode", next, true);
      post({ type: "setProp", index: state.selectedIndex, key: "subtitle_display_mode", value: next });
      renderProperties();
    });
    list.appendChild(styleRow);
    if (effSubMode === "bubble") {
      appendSpeechBubbleGroup(list);
    }
  }

  function appendSpeechBubbleGroup(list) {
    const tailVal = (() => {
      const t = String(getPropValue("bubble_tail", "auto"));
      return (t === "left" || t === "right" || t === "none") ? t : "auto";
    })();
    const offX = Math.max(-600, Math.min(600, Math.round(Number(getPropValue("bubble_offset_x", 0)) || 0)));
    const offY = Math.max(-400, Math.min(400, Math.round(Number(getPropValue("bubble_offset_y", 0)) || 0)));

    const hdr = document.createElement("div");
    hdr.className = "prop-section";
    hdr.style.display = "flex";
    hdr.style.alignItems = "center";
    hdr.style.justifyContent = "space-between";
    hdr.innerHTML = `<span>Speech Bubble</span><button type="button" class="reset-link" id="btnResetBubbleProps" style="padding:0 4px;font-size:11.5px;text-transform:none;letter-spacing:0;">Reset</button>`;
    list.appendChild(hdr);

    const tailRow = document.createElement("div");
    tailRow.className = "prop-row";
    tailRow.innerHTML = `
      <span class="prop-label">Bubble side / tail</span>
      <select class="sel" id="propBubbleTail" style="width:100%;">
        <option value="auto"${tailVal === "auto" ? " selected" : ""}>Auto</option>
        <option value="left"${tailVal === "left" ? " selected" : ""}>Right of character (Left tail)</option>
        <option value="right"${tailVal === "right" ? " selected" : ""}>Left of character (Right tail)</option>
        <option value="none"${tailVal === "none" ? " selected" : ""}>No tail</option>
      </select>
    `;
    const tailSel = tailRow.querySelector("select");
    tailSel.addEventListener("change", () => {
      setLocalPropValue("bubble_tail", tailSel.value);
      post({ type: "setProp", index: state.selectedIndex, key: "bubble_tail", value: tailSel.value });
    });
    list.appendChild(tailRow);

    const makeOffsetRow = (key, label, min, max, cur) => {
      const row = document.createElement("div");
      row.className = "prop-row";
      row.innerHTML = `
        <span class="prop-label">${label}</span>
        <div class="slider-row">
          <input class="prop-range" type="range" min="${min}" max="${max}" step="1" value="${cur}">
          <span class="prop-val">${cur}px</span>
        </div>
      `;
      const range = row.querySelector("input");
      const valLbl = row.querySelector(".prop-val");
      range.addEventListener("input", () => {
        const num = Math.max(min, Math.min(max, Math.round(Number(range.value) || 0)));
        valLbl.textContent = `${num}px`;
        setLocalPropValue(key, num);
        post({ type: "setProp", index: state.selectedIndex, key, value: num });
      });
      list.appendChild(row);
    };
    makeOffsetRow("bubble_offset_x", "Bubble offset X", -600, 600, offX);
    makeOffsetRow("bubble_offset_y", "Bubble offset Y", -400, 400, offY);

    hdr.querySelector("#btnResetBubbleProps")?.addEventListener("click", () => {
      setLocalPropValue("bubble_tail", "auto");
      setLocalPropValue("bubble_offset_x", 0);
      setLocalPropValue("bubble_offset_y", 0);
      post({
        type: "setProp",
        index: state.selectedIndex,
        props: { bubble_tail: "auto", bubble_offset_x: 0, bubble_offset_y: 0 }
      });
      renderProperties();
    });
  }

  function renderProperties() {
    const list = el("propList");
    list.innerHTML = "";
    const selChar = state.chars.find((x) => x.index === state.selectedIndex);
    const resetBtn = el("btnResetProps");
    if (selChar && selChar.isBuiltInShittim) {
      if (resetBtn) resetBtn.style.display = "none";
      const live = isLiveChar(selChar);
      const box = document.createElement("div");
      box.className = "shittim-drawer-box";
      box.innerHTML = `
        <div class="shittim-drawer-actions">
          <button type="button" id="drawerShittimWpBtn" class="btn-ba${live ? " live-stop" : ""}"><span>${live ? "Stop wallpaper" : "Set as wallpaper"}</span></button>
          <button type="button" id="drawerShittimDtBtn" class="btn">Customize in Shittim DevTools</button>
        </div>
        <p class="shittim-drawer-hint">Interactive classroom &amp; close-up wallpaper &mdash; customize framing, hitboxes, and voices in Shittim DevTools.</p>
      `;
      list.appendChild(box);
      box.querySelector("#drawerShittimWpBtn")?.addEventListener("click", () => {
        if (isLiveChar(selChar)) {
          post({ type: "stopWallpaper" });
          setDefaultSpeech();
        } else {
          applyWallpaperWithReaction(selChar.index);
        }
      });
      box.querySelector("#drawerShittimDtBtn")?.addEventListener("click", () => {
        openShittimDevToolsForTheme(selChar.shittimTheme);
      });
      return;
    }
    if (resetBtn) resetBtn.style.display = "";
    if (!state.props || !state.props.length) {
      list.innerHTML = `<div style="color:var(--muted);font-size:13px;">No configurable properties in project.json.</div>`;
      return;
    }
    const subShowProp = state.props.find((x) => x.key === "subtitle_show");
    const subEnabled = subShowProp ? Boolean(subShowProp.currentValue) : true;
    const subModeProp = state.props.find((x) => x.key === "subtitle_display_mode");
    const effSubMode = (subModeProp && subModeProp.overridden)
      ? (subModeProp.currentValue === "memorial" ? "memorial" : "bubble")
      : (state.wallpaperSubMode || "bubble");
    const allowSubControls = Boolean(selChar && !selChar.isBuiltInShittim && subEnabled);
    let subStyleInserted = false;
    for (const p of state.props) {
      if (STUDIO_BUBBLE_OVERRIDE_KEYS.has(p.key)) continue;
      if (MEMORIAL_ONLY_SUB_KEYS.has(p.key) && (!subEnabled || effSubMode !== "memorial")) continue;
      if (!evalCondition(p.condition, state.props, effSubMode)) continue;

      if (p.type === "text") {
        const clean = cleanSectionLabel(p.text || p.key);
        if (!clean) continue;
        const sec = document.createElement("div");
        sec.className = /^note:/i.test(clean) ? "prop-note" : "prop-section";
        sec.textContent = clean;
        list.appendChild(sec);
        continue;
      }
      if (p.type === "bool") {
        const row = document.createElement("div");
        row.className = "prop-row-inline";
        row.innerHTML = `
          <span class="prop-label">${esc(p.text || p.key)}</span>
          <label class="we-check"><input type="checkbox" ${p.currentValue ? "checked" : ""}></label>
        `;
        const inp = row.querySelector("input");
        inp.addEventListener("change", () => {
          p.currentValue = inp.checked;
          post({ type: "setProp", index: state.selectedIndex, key: p.key, value: p.currentValue });
          renderProperties();
        });
        list.appendChild(row);
        if (p.key === "subtitle_show" && allowSubControls && !subStyleInserted) {
          appendSubtitleStyleControls(list, effSubMode);
          subStyleInserted = true;
        }
        continue;
      }
      if (p.type === "slider") {
        const row = document.createElement("div");
        row.className = "prop-row";
        const val = typeof p.currentValue === "number" ? p.currentValue : Number(p.currentValue || 0);
        const step = p.step > 0 ? p.step : 1;
        const decimals = step < 1 ? Math.min(3, String(step).split(".")[1]?.length || 2) : 0;
        row.innerHTML = `
          <span class="prop-label">${esc(p.text || p.key)}</span>
          <div class="slider-row">
            <input class="prop-range" type="range" min="${p.minVal}" max="${p.maxVal}" step="${step}" value="${val}">
            <span class="prop-val">${val.toFixed(decimals)}</span>
          </div>
        `;
        const range = row.querySelector("input");
        const valLbl = row.querySelector(".prop-val");
        range.addEventListener("input", () => {
          const num = Number(range.value);
          p.currentValue = num;
          valLbl.textContent = num.toFixed(decimals);
          post({ type: "setProp", index: state.selectedIndex, key: p.key, value: num });
        });
        list.appendChild(row);
        continue;
      }
      if (p.type === "color") {
        const row = document.createElement("div");
        row.className = "prop-row-inline";
        const hex = weColorToHex(p.currentValue);
        row.innerHTML = `
          <span class="prop-label">${esc(p.text || p.key)}</span>
          <div class="color-wrap">
            <span class="prop-val">${hex}</span>
            <input class="prop-color" type="color" value="${hex}">
          </div>
        `;
        const col = row.querySelector("input");
        const valLbl = row.querySelector(".prop-val");
        col.addEventListener("input", () => {
          const we = hexToWeColor(col.value);
          p.currentValue = we;
          valLbl.textContent = col.value;
          post({ type: "setProp", index: state.selectedIndex, key: p.key, value: we });
        });
        list.appendChild(row);
      }
    }
    if (allowSubControls && !subStyleInserted) {
      appendSubtitleStyleControls(list, effSubMode);
    }
  }
)HTML";

  html += R"HTML(  function openExportModalFor(idx) {
    const c = state.chars.find((x) => x.index === idx);
    if (!c) { showToast("Select a lobby first.", "error"); return; }
    if (c.isBuiltInShittim) { showToast("Built-in Shittim Chest wallpapers cannot be exported.", "error"); return; }
    state.exportIdx = c.index;
    el("expFolder").value = c.folderName;
    el("expTitle").value = c.title;
    el("expPreview").value = "";
    el("expPreserve").checked = true;
    el("expErr").textContent = "";
    openModal("exportModal");
    el("expFolder").focus();
  }

  let importMode = "extract";
  let importBusy = false;
  let savedBaadDir = "";
  let baadReady = false;
  let assetStudioReady = false;

  function updateToolsWarningUi() {
    const warnBadge = el("btnImportWarn");
    const row = el("impToolsAutoRow");
    const icon = el("impToolsIcon");
    const msg = el("impToolsMsg");
    const baadBadge = el("impBaadStatus");
    const cliBadge = el("impCliStatus");
    const missing = [];
    if (!baadReady) missing.push("BAAD");
    if (!assetStudioReady) missing.push("AssetStudio.CLI");
    const allReady = missing.length === 0;
    if (warnBadge) {
      warnBadge.classList.toggle("is-hidden", allReady);
      if (!allReady) warnBadge.title = `${missing.join(" & ")} not installed — click Import character to set up`;
    }
    if (baadBadge) {
      baadBadge.textContent = baadReady ? "Ready" : "! Missing";
      baadBadge.className = "tool-status-badge " + (baadReady ? "is-ok" : "is-missing");
    }
    if (cliBadge) {
      cliBadge.textContent = assetStudioReady ? "Ready" : "! Missing";
      cliBadge.className = "tool-status-badge " + (assetStudioReady ? "is-ok" : "is-missing");
    }
    if (row) {
      row.classList.toggle("is-warning", !allReady);
      row.classList.toggle("is-ready", allReady);
    }
    if (icon) {
      icon.innerHTML = allReady
        ? `<svg width="12" height="12" viewBox="0 0 12 12" fill="none" aria-hidden="true"><path d="M2.4 6.2L4.9 8.7L9.6 3.5" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"/></svg>`
        : `<svg width="12" height="12" viewBox="0 0 12 12" aria-hidden="true"><rect x="5.05" y="1.65" width="1.9" height="5.25" rx="0.95" fill="currentColor"/><circle cx="6" cy="9.3" r="1.05" fill="currentColor"/></svg>`;
    }
    if (msg) {
      if (allReady) {
        msg.innerHTML = "<b>BAAD &amp; AssetStudio.CLI</b> are installed and ready. You can re-run <b>Download tools</b> anytime to update.";
      } else {
        msg.innerHTML = `<b>${missing.join(" &amp; ")}</b> ${missing.length > 1 ? "are" : "is"} not installed yet. Click <b>Download tools</b> to fetch the latest official releases automatically.`;
      }
    }
  }
  let savedCliPath = "";
  let curatedPresets = [];
  let impAutoSyncedFolder = "";
  let impAutoSyncedTitle = "";

  function renderPresetOptions(queryText) {
    const wrap = el("impPresetWrap");
    const sel = el("impPresetSelect");
    const cnt = el("impPresetCount");
    if (!wrap || !sel) return;
    if (!curatedPresets.length) {
      wrap.style.display = "none";
      return;
    }
    wrap.style.display = "flex";
    const q = (queryText || "").trim().toLowerCase();
    const prev = sel.value;
    const matched = q
      ? curatedPresets.filter((p) =>
          (p.title || "").toLowerCase().includes(q) ||
          (p.charId || "").toLowerCase().includes(q) ||
          (p.id || "").toLowerCase().includes(q))
      : curatedPresets;
    if (cnt) cnt.textContent = `(${matched.length}/${curatedPresets.length} ready)`;
    sel.innerHTML = `<option value="">-- Manual (no preset) --</option>` +
      matched.map((p) => `<option value="${esc(p.id)}">${esc(p.title)} (${esc(p.charId)})</option>`).join("");
    if (prev && matched.some((p) => p.id === prev)) sel.value = prev;
  }

  function applySelectedPreset(presetId) {
    const hint = el("impPresetHint");
    const p = curatedPresets.find((x) => x.id === presetId);
    if (!p) {
      if (hint) { hint.style.display = "none"; hint.textContent = ""; }
      return;
    }
    el("impCharId").value = p.charId || "";
    el("impBgmTrack").value = p.bgmSource === "preset" ? "" : (p.bgmFilter || p.bgmFile || "");
    el("impServer").value = p.server || "japan";
    el("impFolder").value = p.folderName || p.id || "";
    el("impTitle").value = p.title || p.charId || "";
    impAutoSyncedFolder = el("impFolder").value;
    impAutoSyncedTitle = el("impTitle").value;
    if (hint) {
      const extras = ["tuned config & masks"];
      if (p.hasPreview) extras.push("preview.gif");
      if (p.hasBgmAsset) extras.push("bundled BGM");
      hint.textContent = `Preset overlay: ${extras.join(", ")}. Raw Spine/voice assets will be fetched via BAAD.`;
      hint.style.display = "block";
    }
  }

  if (el("impPresetSearch")) {
    el("impPresetSearch").addEventListener("input", (e) => renderPresetOptions(e.target.value));
  }
  if (el("impPresetSelect")) {
    el("impPresetSelect").addEventListener("change", (e) => applySelectedPreset(e.target.value));
  }

  function setImportMode(mode) {
    importMode = mode === "raw" ? "raw" : "extract";
    document.querySelectorAll(".imp-tab[data-imp-mode]").forEach((b) => {
      b.classList.toggle("active", b.dataset.impMode === importMode);
    });
    el("impExtractPane").style.display = importMode === "extract" ? "flex" : "none";
    el("impRawPane").style.display = importMode === "raw" ? "flex" : "none";
    el("impSubmit").textContent = importBusy
      ? "Extracting..."
      : (importMode === "extract" ? "Extract and import" : "Import character");
    el("impErr").textContent = "";
  }

  function setImportBusy(busy, busyLabel) {
    importBusy = !!busy;
    el("impSubmit").disabled = importBusy;
    if (el("impDownloadTools")) {
      el("impDownloadTools").disabled = importBusy;
      el("impDownloadTools").textContent = (importBusy && busyLabel === "Downloading...") ? "Downloading..." : "Download tools";
    }
    if (el("impDownloadAllPresets")) {
      el("impDownloadAllPresets").disabled = importBusy;
      el("impDownloadAllPresets").textContent = (importBusy && busyLabel === "Downloading all...") ? "Downloading all..." : "Download all presets";
    }
    if (el("impStopBatch")) {
      const showStop = importBusy && busyLabel === "Downloading all...";
      el("impStopBatch").style.display = showStop ? "inline-flex" : "none";
      if (!showStop) { el("impStopBatch").disabled = false; el("impStopBatch").textContent = "Stop"; }
    }
    el("impSubmit").textContent = importBusy
      ? (busyLabel || "Extracting...")
      : (importMode === "extract" ? "Extract and import" : "Import character");
  }

  if (el("impDownloadAllPresets")) {
    el("impDownloadAllPresets").addEventListener("click", () => {
      if (importBusy || !curatedPresets.length) return;
      el("impErr").textContent = "";
      const baadDir = el("impBaadDir").value.trim();
      const assetStudioCliPath = el("impCliPath").value.trim();
      if (!baadDir || !baadReady) {
        el("impErr").textContent = state.isLinux
          ? "BAAD (baad and baax) is missing — locate your BAAD folder."
          : "BAAD (baad.exe) is missing — click Download tools or locate your BAAD folder.";
        return;
      }
      if (!assetStudioCliPath || !assetStudioReady) {
        el("impErr").textContent = state.isLinux
          ? "AssetStudio.CLI is missing — locate AssetStudio.CLI."
          : "AssetStudio.CLI.exe is missing — click Download tools or locate AssetStudio.CLI.exe.";
        return;
      }
      el("impLog").textContent = `Starting batch import for ${curatedPresets.length} presets...\n`;
      el("impLog").classList.add("show");
      if (el("impProgressWrap")) {
        el("impProgressWrap").style.display = "flex";
        el("impProgressLabel").textContent = `0 / ${curatedPresets.length} — Starting...`;
        el("impProgressPct").textContent = "0%";
        el("impProgressFill").style.width = "0%";
        el("impProgressStats").textContent = "Imported: 0 · Skipped: 0 · Failed: 0";
      }
      setImportBusy(true, "Downloading all...");
      post({
        type: "importAllPresets",
        baadDir,
        assetStudioCliPath,
        server: el("impServer").value,
        platform: el("impPlatform").value,
      });
    });
  }
  if (el("impStopBatch")) {
    el("impStopBatch").addEventListener("click", () => {
      el("impStopBatch").disabled = true;
      el("impStopBatch").textContent = "Stopping...";
      post({ type: "cancelImportBatch" });
    });
  }

  function openImportModal() {
    el("impRawDir").value = "";
    el("impBaadDir").value = savedBaadDir;
    el("impCliPath").value = savedCliPath;
    el("impCharId").value = "";
    el("impBgmTrack").value = "";
    el("impBundleDir").value = "";
    el("impFolder").value = "";
    el("impTitle").value = "";
    if (el("impPresetSearch")) el("impPresetSearch").value = "";
    if (el("impPresetSelect")) el("impPresetSelect").value = "";
    if (el("impPresetHint")) { el("impPresetHint").style.display = "none"; el("impPresetHint").textContent = ""; }
    if (el("impProgressWrap")) el("impProgressWrap").style.display = "none";
    renderPresetOptions("");
    impAutoSyncedFolder = "";
    impAutoSyncedTitle = "";
    el("impErr").textContent = "";
    el("impLog").textContent = "";
    el("impLog").classList.remove("show");
    if (el("impToolsAutoRow")) el("impToolsAutoRow").style.display = state.isLinux ? "none" : "flex";
    updateToolsWarningUi();
    setImportBusy(false);
    setImportMode("extract");
    openModal("importModal");
  }

  // Stage interaction (Arona / Plana)
  function cycleSpeech() {
    const talks = getDevCfg().talks;
    if (talks && talks.length) {
      const entry = talks[state.speechIdx % talks.length];
      state.speechIdx = (state.speechIdx + 1) % talks.length;
      setSpeech(entry.text);
      if (entry.voice) ShittimVoice.play(entry.voice);
      return;
    }
    const lines = SPEECH_LINES[state.theme] || SPEECH_LINES.arona;
    state.speechIdx = (state.speechIdx + 1) % lines.length;
    setSpeech(lines[state.speechIdx]);
  }
  stageInteract.addEventListener("pointerdown", (e) => {
    if (!state.liveEnabled) { if (e.button === 0) cycleSpeech(); return; }
    ShittimSpine.handleStagePointerDown(e);
  });
  stageInteract.addEventListener("pointermove", (e) => {
    if (state.liveEnabled) ShittimSpine.handleStagePointerMove(e);
  });
  stageInteract.addEventListener("pointerup", (e) => {
    if (state.liveEnabled) ShittimSpine.handleStagePointerUp(e);
  });
  stageInteract.addEventListener("pointercancel", (e) => {
    if (state.liveEnabled) ShittimSpine.handleStagePointerUp(e);
  });
  stageInteract.addEventListener("keydown", (e) => {
    if (e.key === "Enter" || e.key === " ") {
      e.preventDefault();
      if (!state.liveEnabled) { cycleSpeech(); return; }
      ShittimSpine.handleKeyboardInteract();
    }
  });
)HTML";

  html += R"HTML(  // Shittim Chest Settings + DevTools View mounted inside #workspacePanel
  if (el("settingsView") && workspacePanel) workspacePanel.appendChild(el("settingsView"));
  let dtOpen = false;
  let dtTab = "stage";
  let settingsTab = "general";

  function setSettingsTab(tab) {
    settingsTab = tab === "devtools" ? "devtools" : "general";
    const isDt = settingsTab === "devtools";
    document.querySelectorAll(".dt-tab[data-settings-tab]").forEach((b) => b.classList.toggle("active", b.dataset.settingsTab === settingsTab));
    el("settingsPaneGeneral").classList.toggle("is-hidden", isDt);
    el("settingsFootGeneral").classList.toggle("is-hidden", isDt);
    el("settingsPaneDevtools").classList.toggle("is-hidden", !isDt);
    dtOpen = isDt && workspacePanel.classList.contains("settings-active");
    if (dtOpen) syncDevToolsUi();
    else syncSettingsAudioUi();
  }

  function setDevToolsOpen(open) {
    if (open) {
      openSettingsModal("devtools");
    } else {
      closeSettingsView();
    }
  }

  function setDevToolsTab(tab) {
    dtTab = tab;
    document.querySelectorAll(".dt-tab[data-dt-tab]").forEach((b) => b.classList.toggle("active", b.dataset.dtTab === tab));
    document.querySelectorAll(".dt-pane[data-dt-pane]").forEach((p) => p.classList.toggle("active", p.dataset.dtPane === tab));
  }

  function renderVoiceCardList(listEl, items, onDelete) {
    if (!listEl) return;
    const tCfg = SHITTIM_THEMES[state.theme] || SHITTIM_THEMES.arona;
    listEl.innerHTML = "";
    items.forEach((t, idx) => {
      const card = document.createElement("div");
      card.className = "dt-talk-card";
      const voiceOpts = [`<option value="">(No voice)</option>`]
        .concat(tCfg.voices.map((v) => `<option value="${esc(v)}"${v === t.voice ? " selected" : ""}>${esc(v)}</option>`))
        .join("");
      const exprOpts = [`<option value="">—</option>`]
        .concat(tCfg.expressions.map((c) => `<option value="${c}"${c === t.expression ? " selected" : ""}>${c}</option>`))
        .join("");
      card.innerHTML = `
        <div class="dt-talk-top">
          <select class="sel dt-voice-sel" title="Voice file">${voiceOpts}</select>
          <select class="sel dt-expr-sel" title="Expression">${exprOpts}</select>
          <button type="button" class="btn sm dt-play-btn" title="Preview voice & expression">Play</button>
          <button type="button" class="icon-close dt-del-btn" title="Remove entry">&times;</button>
        </div>
        <div class="dt-talk-bot">
          <input type="text" class="dt-input" value="${esc(t.text)}" placeholder="Speech bubble text">
        </div>
      `;
      card.querySelector(".dt-voice-sel").addEventListener("change", (e) => { t.voice = e.target.value; saveDevConfigs(); });
      card.querySelector(".dt-expr-sel").addEventListener("change", (e) => { t.expression = e.target.value; saveDevConfigs(); });
      card.querySelector(".dt-input").addEventListener("input", (e) => { t.text = e.target.value; saveDevConfigs(); });
      card.querySelector(".dt-play-btn").addEventListener("click", () => ShittimSpine.triggerTalk(t));
      card.querySelector(".dt-del-btn").addEventListener("click", () => onDelete(idx));
      listEl.appendChild(card);
    });
  }

)HTML";

  html += R"HTML(  function collectThemeClassroomVoices(themeName) {
    const tCfg = SHITTIM_THEMES[themeName] || SHITTIM_THEMES.arona;
    const map = tCfg.idleVoices || {};
    const seen = new Set();
    const out = [];
    const pushFile = (pose, item) => {
      if (Array.isArray(item)) { item.forEach((x) => pushFile(pose, x)); return; }
      if (typeof item !== "string" || !item || seen.has(item)) return;
      if (!CLASSROOM_VOICE_SUBTITLES[item]) return;
      seen.add(item);
      out.push({ pose, voice: item, text: CLASSROOM_VOICE_SUBTITLES[item] });
    };
    for (const [pose, prof] of Object.entries(map)) {
      if (!prof) continue;
      (prof.inPool || []).forEach((x) => pushFile(pose, x));
      (prof.talkPool || []).forEach((x) => pushFile(pose, x));
      (prof.exitPool || []).forEach((x) => pushFile(pose, x));
      if (Array.isArray(prof.companions)) {
        prof.companions.forEach((comp) => {
          if (!comp) return;
          const compPose = comp.anim ? `${pose}+${comp.anim}` : pose;
          (comp.inPool || []).forEach((x) => pushFile(compPose, x));
          (comp.talkPool || []).forEach((x) => pushFile(compPose, x));
          (comp.exitPool || []).forEach((x) => pushFile(compPose, x));
          (comp.followUpPool || []).forEach((x) => pushFile(compPose, x));
        });
      }
    }
    return out;
  }

  function renderClassroomTalksEditor() {
    const listEl = el("dtClassroomTalkList");
    if (!listEl) return;
    const cfg = getDevCfg();
    if (!cfg.classroomBubbles) cfg.classroomBubbles = {};
    const entries = collectThemeClassroomVoices(state.theme);
    listEl.innerHTML = "";
    entries.forEach((entry) => {
      const cur = cfg.classroomBubbles[entry.voice] || { side: "auto", x: 0, y: 0 };
      const card = document.createElement("div");
      card.className = "dt-talk-card";
      card.innerHTML = `
        <div class="dt-talk-top" style="justify-content:space-between;gap:6px;">
          <span style="font-size:11.5px;font-weight:600;color:var(--text);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;" title="${entry.voice}">[${entry.pose}] ${entry.voice}</span>
          <button type="button" class="btn sm dt-play-btn" title="Preview voice &amp; bubble">▶</button>
        </div>
        <div style="font-size:11.5px;color:var(--muted);margin:2px 0 6px;line-height:1.3;">${entry.text.replace(/</g, "&lt;")}</div>
        <div style="display:grid;grid-template-columns:1.1fr 1fr 1fr;gap:6px;align-items:center;">
          <select class="sel dt-cb-side" style="height:26px;font-size:11.5px;padding:0 6px;">
            <option value="auto"${cur.side === "auto" ? " selected" : ""}>Auto</option>
            <option value="left"${cur.side === "left" ? " selected" : ""}>Left</option>
            <option value="right"${cur.side === "right" ? " selected" : ""}>Right</option>
          </select>
          <label style="display:flex;align-items:center;gap:4px;font-size:11px;color:var(--muted);">X<input type="number" class="dt-input dt-cb-x" min="-600" max="600" step="4" value="${Math.round(cur.x || 0)}" style="width:100%;height:26px;padding:0 6px;"></label>
          <label style="display:flex;align-items:center;gap:4px;font-size:11px;color:var(--muted);">Y<input type="number" class="dt-input dt-cb-y" min="-500" max="500" step="4" value="${Math.round(cur.y || 0)}" style="width:100%;height:26px;padding:0 6px;"></label>
        </div>
      `;
      const commit = (playAudio) => {
        const side = card.querySelector(".dt-cb-side").value || "auto";
        const x = Number(card.querySelector(".dt-cb-x").value) || 0;
        const y = Number(card.querySelector(".dt-cb-y").value) || 0;
        cfg.classroomBubbles[entry.voice] = { side, x, y };
        saveDevConfigs();
        setClassroomVoiceSpeech(entry.voice);
        if (playAudio && typeof ShittimVoice !== "undefined") {
          ShittimVoice.play(entry.voice, () => hideSpeech(800));
        } else {
          hideSpeech(4000);
        }
      };
      card.querySelector(".dt-cb-side").addEventListener("change", () => commit(false));
      card.querySelector(".dt-cb-x").addEventListener("input", () => commit(false));
      card.querySelector(".dt-cb-y").addEventListener("input", () => commit(false));
      card.querySelector(".dt-play-btn").addEventListener("click", () => commit(true));
      listEl.appendChild(card);
    });
  }

  function renderTalksEditor() {
    const cfg = getDevCfg();
    renderVoiceCardList(el("dtWorkInList"), cfg.workIns, (idx) => {
      cfg.workIns.splice(idx, 1);
      saveDevConfigs();
      renderTalksEditor();
    });
    renderVoiceCardList(el("dtTalkList"), cfg.talks, (idx) => {
      cfg.talks.splice(idx, 1);
      saveDevConfigs();
      renderTalksEditor();
    });
    renderClassroomTalksEditor();
  }

  function syncDevToolsUi() {
    const cfg = getDevCfg();
    const tCfg = SHITTIM_THEMES[state.theme] || SHITTIM_THEMES.arona;
    const st = ShittimSpine.getStatus();
    el("dtCharBadge").textContent = state.theme === "plana" ? "Plana" : "Arona";
    el("dtBackClassroom").disabled = !st.inCloseUp;

    const idleSel = el("dtIdleSel");
    idleSel.innerHTML = `<option value="random">Random (${tCfg.idles.length} poses)</option>`
      + tCfg.idles.map((n) => `<option value="${n}">${n}</option>`).join("");
    idleSel.value = cfg.stage.idle || "random";

    const bindVal = (id, valId, val, fmt) => {
      el(id).value = val;
      el(valId).textContent = fmt(val);
    };
    bindVal("dtStageZoom", "dtStageZoomVal", cfg.stage.zoom, (v) => Number(v).toFixed(2));
    bindVal("dtTimeScale", "dtTimeScaleVal", cfg.stage.timeScale, (v) => Number(v).toFixed(2));
    bindVal("dtStageOffX", "dtStageOffXVal", cfg.stage.offsetX, (v) => String(Math.round(v)));
    bindVal("dtStageOffY", "dtStageOffYVal", cfg.stage.offsetY, (v) => String(Math.round(v)));
    bindVal("dtHoloDur", "dtHoloDurVal", cfg.stage.holoDurationMs, (v) => String(Math.round(v)));
    bindVal("dtHoloGlow", "dtHoloGlowVal", cfg.stage.holoGlow, (v) => Number(v).toFixed(2));
    el("dtStageBubSide").value = cfg.stage.bubbleSide || "auto";
    bindVal("dtStageBubX", "dtStageBubXVal", cfg.stage.bubbleX || 0, (v) => String(Math.round(v)));
    bindVal("dtStageBubY", "dtStageBubYVal", cfg.stage.bubbleY || 0, (v) => String(Math.round(v)));
    bindVal("dtSprScale", "dtSprScaleVal", cfg.closeup.scale, (v) => Number(v).toFixed(2));
    bindVal("dtEyeStr", "dtEyeStrVal", cfg.closeup.eyeStrength, (v) => Number(v).toFixed(2));
    bindVal("dtPatStr", "dtPatStrVal", cfg.closeup.patStrength, (v) => Number(v).toFixed(2));
    bindVal("dtSprOffX", "dtSprOffXVal", cfg.closeup.offsetX, (v) => String(Math.round(v)));
    bindVal("dtSprOffY", "dtSprOffYVal", cfg.closeup.offsetY, (v) => String(Math.round(v)));
    bindVal("dtBubX", "dtBubXVal", cfg.closeup.bubbleX, (v) => String(Math.round(v)));
    bindVal("dtBubY", "dtBubYVal", cfg.closeup.bubbleY, (v) => String(Math.round(v)));
    el("dtShowBubble").checked = Boolean(cfg.closeup.showBubble);
    el("dtShowHb").checked = Boolean(cfg.hitboxes.show);
    bindVal("dtPatX", "dtPatXVal", cfg.hitboxes.pat.x, (v) => Number(v).toFixed(2));
    bindVal("dtPatY", "dtPatYVal", cfg.hitboxes.pat.y, (v) => Number(v).toFixed(2));
    bindVal("dtPatW", "dtPatWVal", cfg.hitboxes.pat.w, (v) => Number(v).toFixed(2));
    bindVal("dtPatH", "dtPatHVal", cfg.hitboxes.pat.h, (v) => Number(v).toFixed(2));
    bindVal("dtTalkX", "dtTalkXVal", cfg.hitboxes.talk.x, (v) => Number(v).toFixed(2));
    bindVal("dtTalkY", "dtTalkYVal", cfg.hitboxes.talk.y, (v) => Number(v).toFixed(2));
    bindVal("dtTalkW", "dtTalkWVal", cfg.hitboxes.talk.w, (v) => Number(v).toFixed(2));
    bindVal("dtTalkH", "dtTalkHVal", cfg.hitboxes.talk.h, (v) => Number(v).toFixed(2));

    // Tab 2: Expressions grid + animation quick buttons
    el("dtExprHint").style.display = st.inCloseUp ? "none" : "";
    const exprGrid = el("dtExprGrid");
    exprGrid.innerHTML = "";
    tCfg.expressions.forEach((code) => {
      const b = document.createElement("button");
      b.type = "button";
      b.className = "dt-expr-btn" + (st.activeExpr === code ? " active" : "");
      b.textContent = code;
      b.disabled = !st.inCloseUp;
      b.addEventListener("click", () => ShittimSpine.setExpression(code));
      exprGrid.appendChild(b);
    });
    el("dtClearExpr").disabled = !st.inCloseUp;
    document.querySelectorAll("[data-dt-anim]").forEach((b) => {
      b.disabled = !st.inCloseUp || !ShittimSpine.hasCloseAnim(b.dataset.dtAnim);
    });

    renderTalksEditor();
    applyBubbleConfig();
    ShittimSpine.updateHitboxOverlay();
  }

  ShittimSpine.setStateListener(() => { if (dtOpen) syncDevToolsUi(); });

  document.querySelectorAll(".dt-tab[data-settings-tab]").forEach((b) => {
    b.addEventListener("click", () => setSettingsTab(b.dataset.settingsTab));
  });
  document.querySelectorAll(".dt-tab[data-dt-tab]").forEach((b) => {
    b.addEventListener("click", () => setDevToolsTab(b.dataset.dtTab));
  });

  function wireSlider(id, valId, fmt, onSet) {
    el(id).addEventListener("input", (e) => {
      const v = Number(e.target.value);
      el(valId).textContent = fmt(v);
      onSet(v);
      saveDevConfigs();
      ShittimSpine.onLayoutChange();
    });
  }
  el("dtIdleSel").addEventListener("change", (e) => {
    getDevCfg().stage.idle = e.target.value;
    saveDevConfigs();
    ShittimSpine.applyClassroomIdle(e.target.value);
  });
  wireSlider("dtStageZoom", "dtStageZoomVal", (v) => v.toFixed(2), (v) => { getDevCfg().stage.zoom = v; });
  wireSlider("dtTimeScale", "dtTimeScaleVal", (v) => v.toFixed(2), (v) => { getDevCfg().stage.timeScale = v; });
  wireSlider("dtStageOffX", "dtStageOffXVal", (v) => String(Math.round(v)), (v) => { getDevCfg().stage.offsetX = v; });
  wireSlider("dtStageOffY", "dtStageOffYVal", (v) => String(Math.round(v)), (v) => { getDevCfg().stage.offsetY = v; });
  wireSlider("dtHoloDur", "dtHoloDurVal", (v) => String(Math.round(v)), (v) => { getDevCfg().stage.holoDurationMs = Math.round(v); });
  wireSlider("dtHoloGlow", "dtHoloGlowVal", (v) => v.toFixed(2), (v) => { getDevCfg().stage.holoGlow = v; });
  el("dtReplayHolo").addEventListener("click", () => ShittimSpine.replayTransition());
  function previewClassroomBubbleIfHidden() {
    const b = el("speechBubble");
    if (b && b.classList.contains("is-hidden")) {
      setSpeech(state.theme === "plana" ? "Sensei?" : "Sensei!");
      hideSpeech(4000);
    } else {
      applyBubbleConfig();
    }
  }
  el("dtStageBubSide").addEventListener("change", (e) => {
    getDevCfg().stage.bubbleSide = e.target.value;
    saveDevConfigs();
    previewClassroomBubbleIfHidden();
  });
  wireSlider("dtStageBubX", "dtStageBubXVal", (v) => String(Math.round(v)), (v) => { getDevCfg().stage.bubbleX = v; previewClassroomBubbleIfHidden(); });
  wireSlider("dtStageBubY", "dtStageBubYVal", (v) => String(Math.round(v)), (v) => { getDevCfg().stage.bubbleY = v; previewClassroomBubbleIfHidden(); });
  wireSlider("dtSprScale", "dtSprScaleVal", (v) => v.toFixed(2), (v) => { getDevCfg().closeup.scale = v; });
  wireSlider("dtEyeStr", "dtEyeStrVal", (v) => v.toFixed(2), (v) => { getDevCfg().closeup.eyeStrength = v; });
  wireSlider("dtPatStr", "dtPatStrVal", (v) => v.toFixed(2), (v) => { getDevCfg().closeup.patStrength = v; });
  wireSlider("dtSprOffX", "dtSprOffXVal", (v) => String(Math.round(v)), (v) => { getDevCfg().closeup.offsetX = v; });
  wireSlider("dtSprOffY", "dtSprOffYVal", (v) => String(Math.round(v)), (v) => { getDevCfg().closeup.offsetY = v; });
  wireSlider("dtBubX", "dtBubXVal", (v) => String(Math.round(v)), (v) => { getDevCfg().closeup.bubbleX = v; applyBubbleConfig(); });
  wireSlider("dtBubY", "dtBubYVal", (v) => String(Math.round(v)), (v) => { getDevCfg().closeup.bubbleY = v; applyBubbleConfig(); });
  el("dtShowBubble").addEventListener("change", (e) => {
    getDevCfg().closeup.showBubble = e.target.checked;
    saveDevConfigs();
    applyBubbleConfig();
  });
  el("dtShowHb").addEventListener("change", (e) => {
    getDevCfg().hitboxes.show = e.target.checked;
    saveDevConfigs();
    ShittimSpine.updateHitboxOverlay();
  });
  wireSlider("dtPatX", "dtPatXVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.pat.x = v; });
  wireSlider("dtPatY", "dtPatYVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.pat.y = v; });
  wireSlider("dtPatW", "dtPatWVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.pat.w = v; });
  wireSlider("dtPatH", "dtPatHVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.pat.h = v; });
  wireSlider("dtTalkX", "dtTalkXVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.talk.x = v; });
  wireSlider("dtTalkY", "dtTalkYVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.talk.y = v; });
  wireSlider("dtTalkW", "dtTalkWVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.talk.w = v; });
  wireSlider("dtTalkH", "dtTalkHVal", (v) => v.toFixed(2), (v) => { getDevCfg().hitboxes.talk.h = v; });

  el("dtClearExpr").addEventListener("click", () => ShittimSpine.setExpression(""));
  document.querySelectorAll("[data-dt-anim]").forEach((b) => {
    b.addEventListener("click", () => ShittimSpine.triggerTestAnim(b.dataset.dtAnim));
  });

  el("dtAddWorkIn").addEventListener("click", () => {
    const tCfg = SHITTIM_THEMES[state.theme] || SHITTIM_THEMES.arona;
    getDevCfg().workIns.push({ voice: tCfg.voices[0] || "", expression: "01", text: "New greeting...", group: "" });
    saveDevConfigs();
    renderTalksEditor();
  });
  el("dtAddTalk").addEventListener("click", () => {
    const tCfg = SHITTIM_THEMES[state.theme] || SHITTIM_THEMES.arona;
    getDevCfg().talks.push({ voice: tCfg.voices[0] || "", expression: "01", text: "New talk line..." });
    saveDevConfigs();
    renderTalksEditor();
  });

  el("dtBackClassroom").addEventListener("click", () => ShittimSpine.backToClassroom());
  el("dtSaveConfig").addEventListener("click", () => {
    saveDevConfigs();
    ShittimSpine.syncLoop();
    ShittimSpine.onLayoutChange();
    showToast("Shittim config saved.", "success");
  });
  el("dtReset").addEventListener("click", () => {
    devConfigs[state.theme] = makeDefaultDevConfig(state.theme);
    saveDevConfigs();
    syncDevToolsUi();
    ShittimSpine.applyClassroomIdle("random");
    ShittimSpine.syncLoop();
    ShittimSpine.onLayoutChange();
    showToast("DevTools reset to defaults.", "info");
  });
)HTML";

  html += R"HTML(

  // Top bar controls
  document.querySelectorAll(".theme-btn[data-theme-pick]").forEach((btn) => {
    btn.addEventListener("click", () => applyTheme(btn.dataset.themePick, true));
  });
  el("btnShittimBgm").addEventListener("click", () => ShittimBgm.setEnabled(!state.bgmEnabled, true));
  el("setLiveMode").addEventListener("change", (e) => setLiveClassroom(e.target.value, true));
  ShittimBgm.syncUi();

  function syncSettingsAudioUi() {
    const vCfg = getDevCfg().voice;
    el("setVoiceVol").value = String(vCfg.volume);
    el("setVoiceVolVal").textContent = Math.round(vCfg.volume * 100) + "%";
    el("setVoiceMute").checked = Boolean(vCfg.muted);
    ShittimBgm.syncUi();
  }
)HTML";

  html += R"HTML(  function setCleanUiMode(enabled, persist = true) {
    const on = Boolean(enabled);
    const changed = state.cleanUiMode !== on;
    state.cleanUiMode = on;
    if (changed && persist) beginUiTransition(320);
    document.documentElement.classList.toggle("clean-ui", on);
    const cb = el("setCleanUiMode");
    if (cb) cb.checked = on;
    const btn = el("btnCleanUi");
    if (btn) btn.classList.toggle("on", on);
    if (on) {
      hideCtxMenu();
      closeSettingsView();
    }
    if (changed) ShittimSpine.onLayoutChange({ animate: persist });
    if (persist) {
      persistUiPref("shittim_clean_ui", on ? "1" : "0");
    }
  }
  function setShowSubtitles(enabled, persist = true) {
    const on = Boolean(enabled);
    state.showSubtitles = on;
    document.documentElement.classList.toggle("hide-subtitles", !on);
    const cb = el("setShowSubtitles");
    if (cb) cb.checked = on;
    const styleRow = el("setSubtitleStyleRow");
    if (styleRow) styleRow.style.display = on ? "" : "none";
    const wpSubRow = el("setWallpaperSubModeRow");
    if (wpSubRow) wpSubRow.style.display = on ? "" : "none";
    if (persist) {
      persistUiPref("shittim_show_subtitles", on ? "1" : "0");
    }
  }
  function setSubtitleStyle(_style, persist = false) {
    state.subtitleStyle = "comic";
    document.documentElement.dataset.subtitleStyle = "comic";
    applyBubbleConfig();
    if (persist) {
      persistUiPref("shittim_subtitle_style", "comic");
    }
  }
  function setWallpaperSubMode(mode, persist = true) {
    const next = (mode === "memorial") ? "memorial" : "bubble";
    state.wallpaperSubMode = next;
    const sel = el("setWallpaperSubMode");
    if (sel) sel.value = next;
    if (persist) {
      persistUiPref("shittim_wallpaper_sub_mode", next);
    }
    if (state.selectedIndex >= 0 && el("propList")) {
      renderProperties();
    }
  }
  function setClickFx(enabled, persist = true) {
    const on = Boolean(enabled);
    state.clickFxEnabled = on;
    const cb = el("setClickFx");
    if (cb) cb.checked = on;
    if (window.ShittimClickFx) window.ShittimClickFx.setEnabled(on);
    post({ type: "setClickFx", enabled: on });
    if (persist) {
      persistUiPref("shittim_click_fx", on ? "1" : "0");
    }
  }
  try {
    setCleanUiMode(localStorage.getItem("shittim_clean_ui") === "1", false);
    const savedSub = localStorage.getItem("shittim_show_subtitles");
    setShowSubtitles(savedSub === null ? true : savedSub !== "0", false);
    setSubtitleStyle(localStorage.getItem("shittim_subtitle_style") || "comic", false);
    setWallpaperSubMode(localStorage.getItem("shittim_wallpaper_sub_mode") || "bubble", false);
    const savedClickFx = localStorage.getItem("shittim_click_fx");
    setClickFx(savedClickFx === null ? true : savedClickFx !== "0", false);
  } catch (_) {}

  function syncStartupActionVisibility() {
    const fld = el("setStartupActionField");
    const cb = el("setLaunchOnStartup");
    if (fld && cb) fld.style.display = cb.checked ? "" : "none";
  }
  function syncHighPriorityStartupUi() {
    const isHp = Boolean(state.highPriorityStartup);
    const btn = el("setHighPriorityBtn");
    const icon = el("setHighPriorityIcon");
    const txt = el("setHighPriorityBtnText");
    if (btn) {
      btn.classList.toggle("hp-active", isHp);
      btn.title = isHp
        ? "High-priority startup is active (Task Scheduler). Click to switch back to standard startup."
        : "Use Windows Task Scheduler to bypass Windows startup delay.";
    }
    if (icon) {
      icon.innerHTML = isHp
        ? '<svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z"/><path d="M9 12l2 2 4-4"/></svg>'
        : '<svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z"/></svg>';
    }
    if (txt) txt.textContent = isHp ? "High priority" : "Set high priority";
    syncStartupActionVisibility();
  }
  function openSettingsModal(initialTab = "general") {
    el("setGpu").value = state.gpuPreference === "dgpu" ? "dgpu" : "igpu";
    el("setLiveMode").value = state.liveMode || "off";
    if (el("setClassroomFps")) el("setClassroomFps").value = String((state.classroomFps === 0 || state.classroomFps === 30 || state.classroomFps === 60) ? state.classroomFps : 60);
    if (el("setDevtoolsFps")) el("setDevtoolsFps").value = String((state.devtoolsFps === 0 || state.devtoolsFps === 30 || state.devtoolsFps === 60) ? state.devtoolsFps : 0);
    el("setStartFullscreen").checked = state.startFullscreen !== false;
    el("setCleanUiMode").checked = Boolean(state.cleanUiMode);
    el("setShowSubtitles").checked = state.showSubtitles !== false;
    if (el("setSubtitleStyle")) el("setSubtitleStyle").value = state.subtitleStyle || "comic";
    if (el("setSubtitleStyleRow")) el("setSubtitleStyleRow").style.display = (state.showSubtitles !== false) ? "" : "none";
    if (el("setWallpaperSubMode")) el("setWallpaperSubMode").value = state.wallpaperSubMode || "bubble";
    if (el("setWallpaperSubModeRow")) el("setWallpaperSubModeRow").style.display = (state.showSubtitles !== false) ? "" : "none";
    if (el("setClickFx")) el("setClickFx").checked = state.clickFxEnabled !== false;
    el("setLaunchOnStartup").checked = Boolean(state.launchOnStartup);
    el("setStartupAction").value = state.startupAction || "both";
    syncHighPriorityStartupUi();
    el("setPbFocused").value = state.playbackOtherFocused || "pause";
    el("setPbMaximized").value = state.playbackOtherMaximized || "pause";
    el("setPbFullscreen").value = state.playbackOtherFullscreen || "pause";
    el("setPbPlayingAudio").value = state.playbackOtherPlayingAudio || "keep_running";
    el("setPbDisplayAsleep").value = state.playbackDisplayAsleep || "stop";
    el("setPbOnBattery").value = state.playbackOnBattery || "keep_running";
    if (el("setAutoCheckUpdates")) el("setAutoCheckUpdates").checked = state.autoCheckUpdates !== false;
    el("setProjectsDir").value = state.weMyProjectsDir || "";
    el("setWorkshopDir").value = state.weWorkshopDir || "";
    syncSettingsAudioUi();
    if (state.panelCollapsed) setPanelCollapsed(false);
    workspacePanel.classList.add("settings-active");
    el("btnSettings").classList.add("on");
    setSettingsTab(initialTab);
  }
  el("btnCleanUi").addEventListener("click", () => setCleanUiMode(!state.cleanUiMode, true));
  el("btnExitCleanUi").addEventListener("click", () => setCleanUiMode(false, true));
  el("setCleanUiMode").addEventListener("change", (e) => setCleanUiMode(e.target.checked, true));
  el("setShowSubtitles").addEventListener("change", (e) => setShowSubtitles(e.target.checked, true));
  if (el("setSubtitleStyle")) el("setSubtitleStyle").addEventListener("change", (e) => setSubtitleStyle(e.target.value, true));
  if (el("setWallpaperSubMode")) el("setWallpaperSubMode").addEventListener("change", (e) => setWallpaperSubMode(e.target.value, true));
  if (el("setClickFx")) el("setClickFx").addEventListener("change", (e) => setClickFx(e.target.checked, true));
  if (el("setClassroomFps")) el("setClassroomFps").addEventListener("change", (e) => {
    const v = Number(e.target.value);
    state.classroomFps = (v === 0 || v === 30 || v === 60) ? v : 60;
    ShittimSpine.syncLoop();
  });
  el("setLaunchOnStartup").addEventListener("change", () => syncStartupActionVisibility());
  el("btnSettings").addEventListener("click", () => {
    if (workspacePanel.classList.contains("settings-active")) closeSettingsView();
    else openSettingsModal("general");
  });
  if (el("btnUpdatePill")) {
    el("btnUpdatePill").addEventListener("click", () => {
      openSettingsModal("general");
      setTimeout(() => {
        const sec = el("setAppVersion");
        if (sec && sec.scrollIntoView) sec.scrollIntoView({ behavior: "smooth", block: "center" });
      }, 80);
    });
  }
  el("btnCloseSettingsView").addEventListener("click", closeSettingsView);
  el("btnCancelSettings").addEventListener("click", closeSettingsView);
  el("setHighPriorityBtn").addEventListener("click", () => {
    const nextHp = !Boolean(state.highPriorityStartup);
    post({
      type: "setHighPriorityStartup",
      enabled: nextHp,
      keepStandardStartup: Boolean(el("setLaunchOnStartup").checked),
    });
  });
  el("setBrowseProjects").addEventListener("click", () => post({ type: "browseSettingsFolder", target: "projects" }));
  el("setClearProjects").addEventListener("click", () => { el("setProjectsDir").value = ""; });
  el("setBrowseWorkshop").addEventListener("click", () => post({ type: "browseSettingsFolder", target: "workshop" }));
  el("setClearWorkshop").addEventListener("click", () => { el("setWorkshopDir").value = ""; });
  el("setBgmTrack").addEventListener("change", (e) => ShittimBgm.setTrack(e.target.value, true));
  el("setBgmVol").addEventListener("input", (e) => ShittimBgm.setVolume(Number(e.target.value), true));
  el("setBgmMute").addEventListener("change", (e) => ShittimBgm.setEnabled(!e.target.checked, true));
  el("setVoiceVol").addEventListener("input", (e) => {
    const v = Number(e.target.value);
    devConfigs.arona.voice.volume = v;
    devConfigs.plana.voice.volume = v;
    saveDevConfigs();
    el("setVoiceVolVal").textContent = Math.round(v * 100) + "%";
    ShittimVoice.sync();
    if (dtOpen) syncDevToolsUi();
  });
  el("setVoiceMute").addEventListener("change", (e) => {
    const muted = Boolean(e.target.checked);
    devConfigs.arona.voice.muted = muted;
    devConfigs.plana.voice.muted = muted;
    saveDevConfigs();
    ShittimVoice.sync();
    if (dtOpen) syncDevToolsUi();
  });
  el("setSave").addEventListener("click", () => {
    const nextGpu = el("setGpu").value === "dgpu" ? "dgpu" : "igpu";
    const rawClsFps = el("setClassroomFps") ? Number(el("setClassroomFps").value) : 60;
    const nextClassroomFps = (rawClsFps === 0 || rawClsFps === 30 || rawClsFps === 60) ? rawClsFps : 60;
    const rawDtFps = el("setDevtoolsFps") ? Number(el("setDevtoolsFps").value) : 0;
    const nextDevtoolsFps = (rawDtFps === 0 || rawDtFps === 30 || rawDtFps === 60) ? rawDtFps : 0;
    const nextProj = el("setProjectsDir").value.trim();
    const nextWork = el("setWorkshopDir").value.trim();
    const nextFs = Boolean(el("setStartFullscreen").checked);
    const nextStartup = Boolean(el("setLaunchOnStartup").checked);
    const nextStartupAction = el("setStartupAction").value || "both";
    const nextPbFocused = el("setPbFocused").value || "pause";
    const nextPbMaximized = el("setPbMaximized").value || "pause";
    const nextPbFullscreen = el("setPbFullscreen").value || "pause";
    const nextPbPlayingAudio = el("setPbPlayingAudio").value || "keep_running";
    const nextPbDisplayAsleep = el("setPbDisplayAsleep").value || "stop";
    const nextPbOnBattery = el("setPbOnBattery").value || "keep_running";
)HTML";

  html += R"HTML(    const nextAutoCheck = el("setAutoCheckUpdates") ? Boolean(el("setAutoCheckUpdates").checked) : true;
    state.gpuPreference = nextGpu;
    state.classroomFps = nextClassroomFps;
    state.devtoolsFps = nextDevtoolsFps;
    ShittimSpine.syncLoop();
    state.weMyProjectsDir = nextProj;
    state.weWorkshopDir = nextWork;
    state.startFullscreen = nextFs;
    state.launchOnStartup = nextStartup;
    state.startupAction = nextStartupAction;
    state.playbackOtherFocused = nextPbFocused;
    state.playbackOtherMaximized = nextPbMaximized;
    state.playbackOtherFullscreen = nextPbFullscreen;
    state.playbackOtherPlayingAudio = nextPbPlayingAudio;
    state.playbackDisplayAsleep = nextPbDisplayAsleep;
    state.playbackOnBattery = nextPbOnBattery;
    state.autoCheckUpdates = nextAutoCheck;
    closeSettingsView();
    flushUiPrefs();
    post({
      type: "saveStudioSettings",
      gpuPreference: nextGpu,
      classroomFps: nextClassroomFps,
      devtoolsFps: nextDevtoolsFps,
      weMyProjectsDir: nextProj,
      weWorkshopDir: nextWork,
      startFullscreen: nextFs,
      launchOnStartup: nextStartup,
      startupAction: nextStartupAction,
      playbackOtherFocused: nextPbFocused,
      playbackOtherMaximized: nextPbMaximized,
      playbackOtherFullscreen: nextPbFullscreen,
      playbackOtherPlayingAudio: nextPbPlayingAudio,
      playbackDisplayAsleep: nextPbDisplayAsleep,
      playbackOnBattery: nextPbOnBattery,
      autoCheckUpdates: nextAutoCheck,
      uiPrefs: collectLocalUiPrefs(),
    });
  });
  el("btnRefresh").addEventListener("click", () => {
    post({ type: "refreshLibrary" });
    showToast("Library refreshed.", "info");
  });
  function syncFullscreenUi(isFs) {
    const btn = el("btnCloseToTray");
    if (btn) btn.classList.toggle("is-hidden", !isFs);
  }
  let closingToTray = false;
  el("btnCloseToTray").addEventListener("click", () => {
    if (closingToTray) return;
    closingToTray = true;
    ShittimSpine.pauseForStudio();
    baTransitionCover(() => {
      document.body.classList.add("is-booting");
      setTimeout(() => {
        const done = () => {
          post({ type: "hideToTray" });
          setTimeout(() => {
            document.body.classList.remove("is-booting");
            closingToTray = false;
          }, 400);
        };
        if (window.baTransition && !REDUCED_MOTION) {
          window.baTransition.reveal().then(done);
        } else {
          done();
        }
      }, 180);
    });
  });
  el("btnImport").addEventListener("click", openImportModal);
  el("btnUpdateAll").addEventListener("click", () => {
    if (!state.chars.length) { showToast("No lobbies in library.", "error"); return; }
    el("updSummary").textContent = `Update production engine files for all ${state.chars.length} lobbies?`;
    openModal("updateModal");
  });
  el("updConfirm").addEventListener("click", () => {
    closeModal("updateModal");
    post({ type: "updateAllConfirm" });
  });

  // Selected hero + drawer actions
  el("btnWallpaper").addEventListener("click", () => {
    if (state.selectedIndex < 0) return;
    const c = state.chars.find((x) => x.index === state.selectedIndex);
    if (isLiveChar(c)) {
      post({ type: "stopWallpaper" });
      setDefaultSpeech();
    } else {
      applyWallpaperWithReaction(state.selectedIndex);
    }
  });
  el("btnStudio").addEventListener("click", () => launchStudioFor(state.selectedIndex));
  el("btnToggleInspector").addEventListener("click", () => setDrawerOpen(!state.drawerOpen));
  el("btnCloseDrawer").addEventListener("click", () => setDrawerOpen(false));
  el("btnResetProps").addEventListener("click", () => {
    if (state.selectedIndex >= 0) {
      post({ type: "resetProps", index: state.selectedIndex });
      showToast("Settings reset to defaults.", "info");
    }
  });

  // Search, filter, sort, density
  searchInput.addEventListener("input", () => {
    state.search = searchInput.value;
    searchClear.classList.toggle("show", state.search.length > 0);
    renderGrid();
  });
  searchClear.addEventListener("click", () => {
    searchInput.value = "";
    state.search = "";
    searchClear.classList.remove("show");
    renderGrid();
    searchInput.focus();
  });
  sortSelect.addEventListener("change", () => { state.sort = sortSelect.value; renderGrid(); });
  document.querySelectorAll(".filter-btn[data-filter]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.filter = btn.dataset.filter;
      document.querySelectorAll(".filter-btn[data-filter]").forEach((x) => x.classList.toggle("active", x === btn));
      renderGrid();
    });
  });
  document.querySelectorAll(".dens-btn[data-dens]").forEach((b) => {
    b.addEventListener("click", () => applyDensity(b.dataset.dens));
  });

  // Context menu wiring
  window.addEventListener("click", (e) => { if (!ctxMenu.contains(e.target)) hideCtxMenu(); });
  window.addEventListener("blur", hideCtxMenu);
  el("gridPane").addEventListener("scroll", () => {
    hideCtxMenu();
    ShittimSpine.noteScroll();
  }, { passive: true });
  document.addEventListener("contextmenu", (e) => {
    if (!e.target.closest(".card") && e.target.tagName !== "INPUT") {
      e.preventDefault();
      hideCtxMenu();
    }
  });
  el("ctxToggleWp").addEventListener("click", () => {
    const idx = state.ctxIdx;
    hideCtxMenu();
    if (idx < 0) return;
    const c = state.chars.find((x) => x.index === idx);
    if (isLiveChar(c)) post({ type: "stopWallpaper" });
    else applyWallpaperWithReaction(idx);
  });
  el("ctxOpenStudio").addEventListener("click", () => {
    const idx = state.ctxIdx;
    hideCtxMenu();
    if (idx >= 0) { state.selectedIndex = idx; launchStudioFor(idx); }
  });
  el("ctxOpenFolder").addEventListener("click", () => {
    const idx = state.ctxIdx;
    hideCtxMenu();
    if (idx >= 0) post({ type: "openFolder", index: idx });
  });
  el("ctxExportWe").addEventListener("click", () => {
    const idx = state.ctxIdx;
    hideCtxMenu();
    if (idx >= 0) openExportModalFor(idx);
  });
  el("ctxResetProps").addEventListener("click", () => {
    const idx = state.ctxIdx;
    hideCtxMenu();
    if (idx >= 0) { post({ type: "resetProps", index: idx }); showToast("Settings reset to defaults.", "info"); }
  });
  el("ctxDeleteWp").addEventListener("click", () => {
    const idx = state.ctxIdx;
    hideCtxMenu();
    if (idx >= 0) openDeleteModalFor(idx);
  });
  document.querySelectorAll("[data-ctx-dens]").forEach((item) => {
    item.addEventListener("click", (e) => {
      e.stopPropagation();
      applyDensity(item.dataset.ctxDens);
      hideCtxMenu();
    });
  });

  // Delete / Export / Import modal actions
)HTML";

  html += R"HTML(  el("delConfirm").addEventListener("click", () => {
    if (state.deleteIdx < 0) return;
    el("delErr").textContent = "";
    post({ type: "deleteCharacterConfirm", index: state.deleteIdx });
  });
  el("expBrowse").addEventListener("click", () => post({ type: "browsePreview" }));
  el("expSubmit").addEventListener("click", () => {
    const folderName = el("expFolder").value.trim();
    const title = el("expTitle").value.trim();
    if (!folderName) { el("expErr").textContent = "Folder name is required."; return; }
    el("expErr").textContent = "";
    post({
      type: "exportWESubmit",
      index: state.exportIdx,
      folderName,
      title: title || folderName,
      previewPath: el("expPreview").value.trim(),
      preserveWorkshopId: el("expPreserve").checked,
    });
  });

  document.querySelectorAll(".imp-tab[data-imp-mode]").forEach((b) => {
    b.addEventListener("click", () => { if (!importBusy) setImportMode(b.dataset.impMode); });
  });
  el("impBrowse").addEventListener("click", () => post({ type: "browseRawFolder" }));
  el("impBrowseBaad").addEventListener("click", () => post({ type: "browseBaadDir" }));
  el("impBrowseCli").addEventListener("click", () => post({ type: "browseAssetStudioCli" }));
  el("impBrowseBundle").addEventListener("click", () => post({ type: "browseBundleFolder" }));
  if (el("impDownloadTools")) {
    el("impDownloadTools").addEventListener("click", () => {
      if (importBusy) return;
      el("impErr").textContent = "";
      el("impLog").textContent = "Starting tool download from official GitHub releases...\n";
      el("impLog").classList.add("show");
      setImportBusy(true, "Downloading...");
      post({ type: "downloadImportTools" });
    });
  }
  let updaterBusy = false;
  let pendingAppUpdate = null;
  function setUpdaterBusy(busy, label) {
    updaterBusy = Boolean(busy);
    if (el("impSyncPresets")) {
      el("impSyncPresets").disabled = updaterBusy || importBusy;
      el("impSyncPresets").textContent = (updaterBusy && label === "Syncing...") ? "Syncing..." : "Sync presets";
    }
    if (el("setSyncPresets")) {
      el("setSyncPresets").disabled = updaterBusy;
      el("setSyncPresets").textContent = (updaterBusy && label === "Syncing...") ? "Syncing..." : "Sync presets";
    }
    if (el("setCheckAppUpdate")) {
      el("setCheckAppUpdate").disabled = updaterBusy;
      el("setCheckAppUpdate").textContent = (updaterBusy && label === "Checking...") ? "Checking..." : "Check for updates";
    }
    if (el("setInstallAppUpdate")) {
      el("setInstallAppUpdate").disabled = updaterBusy;
      if (updaterBusy && label === "Updating...") el("setInstallAppUpdate").textContent = "Downloading & installing...";
    }
    if (!updaterBusy && el("setUpdateProgWrap")) {
      el("setUpdateProgWrap").style.display = "none";
      if (el("setUpdateProgFill")) {
        el("setUpdateProgFill").classList.remove("upd-prog-indet");
        el("setUpdateProgFill").style.width = "0%";
      }
    }
  }
  function triggerSyncPresets(fromImportModal) {
    if (updaterBusy || importBusy) return;
    if (fromImportModal) {
      if (el("impErr")) el("impErr").textContent = "";
      if (el("impLog")) {
        el("impLog").textContent = "Syncing curated presets from GitHub...\n";
        el("impLog").classList.add("show");
      }
      setImportBusy(true, "Syncing...");
    }
    if (el("setUpdateStatus")) el("setUpdateStatus").textContent = "Syncing curated presets from GitHub...";
    setUpdaterBusy(true, "Syncing...");
    post({ type: "syncPresets" });
  }
  if (el("impSyncPresets")) {
    el("impSyncPresets").addEventListener("click", () => triggerSyncPresets(true));
  }
  if (el("setSyncPresets")) {
    el("setSyncPresets").addEventListener("click", () => triggerSyncPresets(false));
  }
  if (el("setCheckAppUpdate")) {
    el("setCheckAppUpdate").addEventListener("click", () => {
      if (updaterBusy) return;
      if (el("setUpdateStatus")) el("setUpdateStatus").textContent = "Checking GitHub Releases for updates...";
      setUpdaterBusy(true, "Checking...");
      post({ type: "checkAppUpdate" });
    });
  }
  if (el("setInstallAppUpdate")) {
    el("setInstallAppUpdate").addEventListener("click", () => {
      if (updaterBusy || importBusy || !pendingAppUpdate || !pendingAppUpdate.assetUrl) return;
      if (el("setUpdateStatus")) el("setUpdateStatus").textContent = "Downloading release package...";
      if (el("setUpdateProgWrap")) el("setUpdateProgWrap").style.display = "flex";
      if (el("setUpdateProgFill")) {
        el("setUpdateProgFill").style.width = "0%";
        el("setUpdateProgFill").classList.add("upd-prog-indet");
      }
      setUpdaterBusy(true, "Updating...");
      post({
        type: "installAppUpdate",
        assetUrl: pendingAppUpdate.assetUrl,
        assetName: pendingAppUpdate.assetName || "",
        sha256Url: pendingAppUpdate.sha256Url || "",
      });
    });
  }
)HTML";

  html += R"HTML(  el("impCharId").addEventListener("input", () => {
    const id = el("impCharId").value.trim();
    const lower = id.toLowerCase();
    if (!el("impFolder").value || el("impFolder").value === impAutoSyncedFolder) {
      el("impFolder").value = lower;
      impAutoSyncedFolder = lower;
    }
    if (!el("impTitle").value || el("impTitle").value === impAutoSyncedTitle) {
      el("impTitle").value = id;
      impAutoSyncedTitle = id;
    }
  });
  el("impSubmit").addEventListener("click", () => {
    if (importBusy) return;
    const folderName = el("impFolder").value.trim();
    const title = el("impTitle").value.trim();
    if (!folderName) { el("impErr").textContent = "Target folder name is required."; return; }
    el("impErr").textContent = "";
    if (importMode === "raw") {
      const rawDir = el("impRawDir").value.trim();
      if (!rawDir) { el("impErr").textContent = "Select a raw extracted character folder."; return; }
      post({ type: "importNewSubmit", rawDir, folderName, title: title || folderName });
      return;
    }
    const baadDir = el("impBaadDir").value.trim();
    const assetStudioCliPath = el("impCliPath").value.trim();
    const charId = el("impCharId").value.trim();
    const bgmTrack = el("impBgmTrack").value.trim();
    const bundleDir = el("impBundleDir").value.trim();
    if (!charId && !bgmTrack && !bundleDir) {
      el("impErr").textContent = "Enter a character ID, BGM track, or select a local .bundle folder.";
      return;
    }
    if ((charId || bgmTrack) && !baadDir) {
      el("impErr").textContent = state.isLinux
        ? "Locate your BAAD folder (baad and baax)."
        : "Locate your BAAD folder (baad.exe and baax.exe).";
      return;
    }
    if ((charId || bundleDir) && !assetStudioCliPath) {
      el("impErr").textContent = state.isLinux
        ? "Locate AssetStudio.CLI."
        : "Locate AssetStudio.CLI.exe.";
      return;
    }
    el("impLog").textContent = "Starting extraction...\n";
    el("impLog").classList.add("show");
    setImportBusy(true);
    post({
      type: "importExtractSubmit",
      baadDir,
      assetStudioCliPath,
      charId,
      bgmTrack,
      bundleDir,
      server: el("impServer").value,
      platform: el("impPlatform").value,
      folderName,
      title: title || charId || folderName,
      presetId: el("impPresetSelect") ? el("impPresetSelect").value : "",
    });
  });

  // Top wallpaper controls
  el("wpPauseBtn").addEventListener("click", () => post({ type: "togglePause" }));
  el("wpMuteBtn").addEventListener("click", () => post({ type: "toggleMute" }));
  el("wpFpsBtn").addEventListener("click", () => {
    const next = state.wallpaper.fps === 30 ? 60 : (state.wallpaper.fps === 60 ? 0 : 30);
    post({ type: "setFps", fps: next });
  });
  el("wpStopBtn").addEventListener("click", () => post({ type: "stopWallpaper" }));

  // Keyboard shortcuts
  window.addEventListener("keydown", (e) => {
    if (e.key === "F11") {
      e.preventDefault();
      post({ type: "toggleFullscreen" });
      return;
    }
    if (e.altKey && (e.key === "d" || e.key === "D")) {
      e.preventDefault();
      setDevToolsOpen(!dtOpen);
      return;
    }
    if (e.key === "Escape") {
      if (state.cleanUiMode) { setCleanUiMode(false, true); return; }
      hideCtxMenu(); closeAllModals(); return;
    }
    const tag = document.activeElement ? document.activeElement.tagName : "";
    const inInput = tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT";
    if (!inInput && !e.ctrlKey && !e.altKey && !e.metaKey && (e.key === "h" || e.key === "H")) {
      e.preventDefault();
      setCleanUiMode(!state.cleanUiMode, true);
      return;
    }
    if (e.key === "/" && !inInput) {
      e.preventDefault();
      searchInput.focus();
    }
  });

  // C++ <-> WebView2 bridge listener
  function applyPlatformPlaceholders(plat) {
    const isLinux = plat === "linux" || (!plat && /linux/i.test((navigator.platform || "") + " " + (navigator.userAgent || "")));
    state.isLinux = isLinux;
    const projIn = el("setProjectsDir");
    const workIn = el("setWorkshopDir");
    const baadIn = el("impBaadDir");
    const cliIn = el("impCliPath");
    const baadLbl = el("impBaadLabelText");
    const cliLbl = el("impCliLabelText");
    const trashNote = el("delTrashNote");
    const startupLbl = el("setStartupLabel");
    if (projIn) {
      projIn.placeholder = isLinux
        ? "Default: ~/.local/share/shittim-chest-studio/lobbies (or Wallpaper Engine myprojects)"
        : "Default: %LOCALAPPDATA%\\Shittim-Chest-Studio\\lobbies (or Wallpaper Engine myprojects)";
    }
    if (workIn) {
      workIn.placeholder = isLinux
        ? "e.g. ~/.local/share/Steam/steamapps/workshop/content/431960"
        : "e.g. C:\\Program Files (x86)\\Steam\\steamapps\\workshop\\content\\431960";
    }
    if (baadLbl) {
      baadLbl.textContent = isLinux ? "BAAD folder (baad and baax)" : "BAAD folder (baad.exe and baax.exe)";
    }
    if (cliLbl) {
      cliLbl.textContent = isLinux ? "AssetStudio CLI (AssetStudio.CLI)" : "AssetStudio CLI (AssetStudio.CLI.exe)";
    }
    if (baadIn) {
      baadIn.placeholder = isLinux
        ? "Locate folder containing baad and baax"
        : "Locate folder containing baad.exe and baax.exe";
    }
    if (cliIn) {
      cliIn.placeholder = isLinux
        ? "Locate AssetStudio.CLI"
        : "Locate AssetStudio.CLI.exe";
    }
    if (trashNote) {
      trashNote.textContent = isLinux
        ? "The folder will be moved to Trash so you can restore it anytime."
        : "The folder will be moved to the Windows Recycle Bin so you can restore it anytime.";
    }
    if (startupLbl) {
      startupLbl.textContent = isLinux
        ? "Run Shittim Chest on system startup"
        : "Run Shittim Chest on Windows startup";
    }
    const hpBtn = el("setHighPriorityBtn");
    if (hpBtn) hpBtn.style.display = isLinux ? "none" : "inline-flex";
  }
  applyPlatformPlaceholders();

  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.addEventListener("message", (ev) => {
      const msg = ev && ev.data;
      if (!msg || !msg.type) return;
      if (msg.type === "clickFxState") {
        if (window.ShittimClickFx) window.ShittimClickFx.setNativeMode(Boolean(msg.nativeActive));
      } else if (msg.type === "libraryData") {
        if (typeof msg.platform === "string") applyPlatformPlaceholders(msg.platform);
        if (window.ShittimClickFx) window.ShittimClickFx.setNativeMode(Boolean(msg.nativeClickFx));
        state.chars = Array.isArray(msg.chars) ? msg.chars : [];
        if (typeof msg.selectedIndex === "number") state.selectedIndex = msg.selectedIndex;
        if (typeof msg.gpuPreference === "string") {
          state.gpuPreference = msg.gpuPreference;
          const sGpu = el("setGpu");
          if (sGpu) sGpu.value = msg.gpuPreference;
        }
        if (typeof msg.devtoolsFps === "number" && (msg.devtoolsFps === 0 || msg.devtoolsFps === 30 || msg.devtoolsFps === 60)) {
          state.devtoolsFps = msg.devtoolsFps;
          if (el("setDevtoolsFps")) el("setDevtoolsFps").value = String(msg.devtoolsFps);
        }
        if (typeof msg.classroomFps === "number" && (msg.classroomFps === 0 || msg.classroomFps === 30 || msg.classroomFps === 60)) {
          state.classroomFps = msg.classroomFps;
          if (el("setClassroomFps")) el("setClassroomFps").value = String(msg.classroomFps);
          ShittimSpine.syncLoop();
        }
        if (typeof msg.weMyProjectsDir === "string") state.weMyProjectsDir = msg.weMyProjectsDir;
        if (typeof msg.weWorkshopDir === "string") state.weWorkshopDir = msg.weWorkshopDir;
        if (typeof msg.startFullscreen === "boolean") state.startFullscreen = msg.startFullscreen;
        if (typeof msg.isFullscreen === "boolean") syncFullscreenUi(msg.isFullscreen);
        if (typeof msg.launchOnStartup === "boolean") state.launchOnStartup = msg.launchOnStartup;
        if (typeof msg.highPriorityStartup === "boolean") state.highPriorityStartup = msg.highPriorityStartup;
        if (typeof msg.startupAction === "string") state.startupAction = msg.startupAction;
        syncHighPriorityStartupUi();
        if (typeof msg.playbackOtherFocused === "string") state.playbackOtherFocused = msg.playbackOtherFocused;
        if (typeof msg.playbackOtherMaximized === "string") state.playbackOtherMaximized = msg.playbackOtherMaximized;
        if (typeof msg.playbackOtherFullscreen === "string") state.playbackOtherFullscreen = msg.playbackOtherFullscreen;
        if (typeof msg.playbackOtherPlayingAudio === "string") state.playbackOtherPlayingAudio = msg.playbackOtherPlayingAudio;
        if (typeof msg.playbackDisplayAsleep === "string") state.playbackDisplayAsleep = msg.playbackDisplayAsleep;
        if (typeof msg.playbackOnBattery === "string") state.playbackOnBattery = msg.playbackOnBattery;
        if (typeof msg.autoCheckUpdates === "boolean") state.autoCheckUpdates = msg.autoCheckUpdates;
        if (typeof msg.appVersion === "string") {
          state.appVersion = msg.appVersion;
          if (el("setAppVersion")) el("setAppVersion").textContent = "v" + msg.appVersion;
        }
        if (typeof msg.baadDir === "string") savedBaadDir = msg.baadDir;
        if (typeof msg.assetStudioCliPath === "string") savedCliPath = msg.assetStudioCliPath;
        if (typeof msg.baadReady === "boolean") baadReady = msg.baadReady;
        else baadReady = Boolean(savedBaadDir);
        if (typeof msg.assetStudioReady === "boolean") assetStudioReady = msg.assetStudioReady;
        else assetStudioReady = Boolean(savedCliPath);
        updateToolsWarningUi();
        if (msg.devToolsConfig && typeof msg.devToolsConfig === "object") {
          devConfigs.arona = mergeDevConfig("arona", msg.devToolsConfig.arona);
          devConfigs.plana = mergeDevConfig("plana", msg.devToolsConfig.plana);
          try { localStorage.setItem(DEVTOOLS_KEY, JSON.stringify(devConfigs)); } catch (_) {}
          applyBubbleConfig();
          if (typeof syncDevToolsUi === "function") syncDevToolsUi();
          if (typeof syncSettingsAudioUi === "function") syncSettingsAudioUi();
        } else if (msg.devToolsConfig === null) {
          let hadLegacy = false;
          try { hadLegacy = Boolean(localStorage.getItem(DEVTOOLS_KEY)); } catch (_) {}
          if (hadLegacy) {
            try { post({ type: "saveDevToolsConfig", config: devConfigs }); } catch (_) {}
          }
        }
        if (Array.isArray(msg.presets)) { curatedPresets = msg.presets; renderPresetOptions(el("impPresetSearch") ? el("impPresetSearch").value : ""); }
)HTML";

  html += R"HTML(        const srvPrefs = (msg.uiPrefs && typeof msg.uiPrefs === "object") ? msg.uiPrefs : null;
        const srvKeys = srvPrefs ? Object.keys(srvPrefs).filter((k) => UI_PREF_KEY_SET.has(k) && typeof srvPrefs[k] === "string") : [];
        if (srvKeys.length > 0) {
          isHydratingUiPrefs = true;
          try {
            for (const k of srvKeys) {
              try { localStorage.setItem(k, srvPrefs[k]); } catch (_) {}
            }
            if (typeof srvPrefs.shittim_theme === "string") {
              const th = srvPrefs.shittim_theme === "plana" ? "plana" : "arona";
              if (th !== state.theme) applyTheme(th, false);
            }
            if (typeof srvPrefs.shittim_bgm_track === "string" && srvPrefs.shittim_bgm_track !== state.bgmTrack) {
              ShittimBgm.setTrack(srvPrefs.shittim_bgm_track, false);
            }
            if (typeof srvPrefs.shittim_bgm_vol === "string") {
              const v = Number(srvPrefs.shittim_bgm_vol);
              if (Number.isFinite(v) && v >= 0 && v <= 1 && Math.abs(v - state.bgmVolume) > 1e-4) {
                ShittimBgm.setVolume(v, false);
              }
            }
            if (typeof srvPrefs.shittim_bgm_enabled === "string") {
              const on = srvPrefs.shittim_bgm_enabled !== "off";
              if (on !== state.bgmEnabled) ShittimBgm.setEnabled(on, false);
            }
            if (typeof srvPrefs.ba_grid_dens === "string" && DENS_MAP[srvPrefs.ba_grid_dens] && srvPrefs.ba_grid_dens !== state.density) {
              applyDensity(srvPrefs.ba_grid_dens, false);
            }
            if (typeof srvPrefs.shittim_panel_width === "string") {
              const w = Number(srvPrefs.shittim_panel_width);
              if (w >= 420 && w !== state.panelWidthPx) applyPanelWidth(w, false);
            }
            if (typeof srvPrefs.shittim_live_classroom === "string" && state.liveInitialized) {
              const raw = srvPrefs.shittim_live_classroom;
              const mode = REDUCED_MOTION ? "off" : ((raw === "always" || raw === "focus" || raw === "off") ? raw : (raw === "on" ? "focus" : "focus"));
              if (mode !== state.liveMode) setLiveClassroom(mode, false);
            }
            if (typeof srvPrefs.shittim_clean_ui === "string") {
              const on = srvPrefs.shittim_clean_ui === "1";
              if (on !== Boolean(state.cleanUiMode)) setCleanUiMode(on, false);
            }
            if (typeof srvPrefs.shittim_show_subtitles === "string") {
              const on = srvPrefs.shittim_show_subtitles !== "0";
              if (on !== Boolean(state.showSubtitles)) setShowSubtitles(on, false);
            }
            if (typeof srvPrefs.shittim_subtitle_style === "string") {
              const st = srvPrefs.shittim_subtitle_style === "pill" ? "pill" : "comic";
              if (st !== state.subtitleStyle) setSubtitleStyle(st, false);
            }
            if (typeof srvPrefs.shittim_wallpaper_sub_mode === "string") {
              const wm = srvPrefs.shittim_wallpaper_sub_mode === "memorial" ? "memorial" : "bubble";
              if (wm !== state.wallpaperSubMode) setWallpaperSubMode(wm, false);
            }
            if (typeof srvPrefs.shittim_click_fx === "string") {
              const on = srvPrefs.shittim_click_fx !== "0";
              if (on !== Boolean(state.clickFxEnabled)) setClickFx(on, false);
            }
          } finally {
            isHydratingUiPrefs = false;
          }
        } else if (!uiPrefsMigrated) {
          uiPrefsMigrated = true;
          const localPrefs = collectLocalUiPrefs();
          if (Object.keys(localPrefs).length > 0) {
            post({ type: "saveUiPrefs", prefs: localPrefs });
          }
        }

        state.thumbRev++;
        renderGrid();
        renderSelectedHero();

        if (!state.liveInitialized) {
          state.liveInitialized = true;
          const savedLive = localStorage.getItem("shittim_live_classroom");
          let initMode = "off";
          if (!REDUCED_MOTION) {
            if (savedLive === "always" || savedLive === "focus" || savedLive === "off") initMode = savedLive;
            else if (savedLive === "on") initMode = "focus";
            else initMode = "focus";
          }
          setLiveClassroom(initMode, false);
        }

        if (!state.autoUpdateChecked && state.autoCheckUpdates !== false) {
          state.autoUpdateChecked = true;
          setTimeout(() => {
            if (!updaterBusy && !importBusy) {
              post({ type: "checkAppUpdate", silent: true });
            }
          }, 3500);
        }

        if (msg.openExportModal && state.selectedIndex >= 0) {
          openExportModalFor(state.selectedIndex);
        }
        if (msg.openShittimSettings) {
          openSettingsModal("general");
        }
)HTML";

  html += R"HTML(        if (!baTrRevealedBoot) {
          baTrRevealedBoot = true;
          baTrBootCoverDone.then(() => {
            document.body.classList.remove("is-booting");
            setTimeout(() => {
              baTransitionReveal();
              if (state.bgmEnabled) ShittimBgm.loadTrack(state.bgmTrack);
            }, 180);
          });
        }
      } else if (msg.type === "baTransitionHold") {
        baTransitionHold(msg.theme);
      } else if (msg.type === "baTransitionReveal") {
        ShittimSpine.resumeFromStudio(true);
        baTransitionReveal(msg.theme);
      } else if (msg.type === "openExportModal") {
        if (state.selectedIndex >= 0) openExportModalFor(state.selectedIndex);
      } else if (msg.type === "openShittimSettings") {
        openSettingsModal("general");
      } else if (msg.type === "fullscreenState") {
        if (typeof msg.isFullscreen === "boolean") syncFullscreenUi(msg.isFullscreen);
      } else if (msg.type === "startupState") {
        if (typeof msg.launchOnStartup === "boolean") {
          state.launchOnStartup = msg.launchOnStartup;
          const cb = el("setLaunchOnStartup");
          if (cb) cb.checked = state.launchOnStartup;
        }
        if (typeof msg.highPriorityStartup === "boolean") {
          state.highPriorityStartup = msg.highPriorityStartup;
        }
        syncHighPriorityStartupUi();
      } else if (msg.type === "wallpaperState") {
        state.wallpaper = Object.assign(state.wallpaper, msg.state || {});
        renderTopWallpaperPill();
        renderGrid();
        renderSelectedHero();
        setDefaultSpeech();
      } else if (msg.type === "charProperties") {
        if (msg.index === state.selectedIndex) {
          state.props = Array.isArray(msg.props) ? msg.props : [];
          renderProperties();
        }
      } else if (msg.type === "previewPicked") {
        if (msg.path) el("expPreview").value = msg.path;
      } else if (msg.type === "rawFolderPicked") {
        if (msg.path) {
          el("impRawDir").value = msg.path;
          if (!el("impFolder").value && msg.folderName) el("impFolder").value = msg.folderName;
          if (!el("impTitle").value && msg.folderName) el("impTitle").value = msg.folderName;
        }
      } else if (msg.type === "settingsFolderPicked") {
        if (msg.path) {
          if (msg.target === "workshop") el("setWorkshopDir").value = msg.path;
          else el("setProjectsDir").value = msg.path;
        }
      } else if (msg.type === "toolPathPicked") {
        if (msg.path) {
          if (msg.target === "baadDir") { savedBaadDir = msg.path; el("impBaadDir").value = msg.path; if (typeof msg.ready === "boolean") baadReady = msg.ready; updateToolsWarningUi(); }
          if (msg.target === "assetStudioCli") { savedCliPath = msg.path; el("impCliPath").value = msg.path; if (typeof msg.ready === "boolean") assetStudioReady = msg.ready; updateToolsWarningUi(); }
          if (msg.target === "bundleDir") {
            el("impBundleDir").value = msg.path;
            if (!el("impFolder").value && msg.folderName) el("impFolder").value = msg.folderName;
            if (!el("impTitle").value && msg.folderName) el("impTitle").value = msg.folderName;
          }
        }
      } else if (msg.type === "toolsDownloadDone") {
        setImportBusy(false);
        if (msg.ok) {
          if (msg.baadDir) { savedBaadDir = msg.baadDir; el("impBaadDir").value = msg.baadDir; }
          if (msg.assetStudioCliPath) { savedCliPath = msg.assetStudioCliPath; el("impCliPath").value = msg.assetStudioCliPath; }
          if (typeof msg.baadReady === "boolean") baadReady = msg.baadReady;
          else baadReady = Boolean(savedBaadDir);
          if (typeof msg.assetStudioReady === "boolean") assetStudioReady = msg.assetStudioReady;
          else assetStudioReady = Boolean(savedCliPath);
          updateToolsWarningUi();
          el("impErr").textContent = "";
          showToast("BAAD, BAAX, and AssetStudio.CLI downloaded and configured.", "success");
        } else {
          el("impErr").textContent = msg.error || "Failed to download tools.";
        }
      } else if (msg.type === "batchProgress") {
        if (el("impProgressWrap")) {
          const total = Math.max(1, msg.total || 1);
          const doneCount = (msg.imported || 0) + (msg.skipped || 0) + (msg.failed || 0);
          const pct = Math.min(100, Math.round((doneCount / total) * 100));
          el("impProgressWrap").style.display = "flex";
          el("impProgressLabel").textContent = `${msg.current || 0} / ${total} — ${msg.title || ""} (${msg.stage || ""})`;
          el("impProgressPct").textContent = `${pct}%`;
          el("impProgressFill").style.width = `${pct}%`;
          el("impProgressStats").textContent = `Imported: ${msg.imported || 0} · Skipped: ${msg.skipped || 0} · Failed: ${msg.failed || 0}`;
        }
      } else if (msg.type === "batchPresetsDone") {
        setImportBusy(false);
        if (el("impProgressWrap")) {
          const total = Math.max(1, curatedPresets.length || 1);
          const doneCount = (msg.imported || 0) + (msg.skipped || 0) + (msg.failed || 0);
          const pct = msg.cancelled ? Math.min(100, Math.round((doneCount / total) * 100)) : 100;
          el("impProgressLabel").textContent = msg.cancelled ? `Stopped (${doneCount} / ${total})` : `Complete (${doneCount} / ${total})`;
          el("impProgressPct").textContent = `${pct}%`;
          el("impProgressFill").style.width = `${pct}%`;
          el("impProgressStats").textContent = `Imported: ${msg.imported || 0} · Skipped: ${msg.skipped || 0} · Failed: ${msg.failed || 0}`;
        }
        const summary = `Batch presets ${msg.cancelled ? "stopped" : "complete"}: ${msg.imported || 0} imported, ${msg.skipped || 0} skipped, ${msg.failed || 0} failed.`;
        showToast(summary, (msg.failed || 0) > 0 ? "info" : "success");
      } else if (msg.type === "updateProgress") {
        const wrap = el("setUpdateProgWrap");
        const fill = el("setUpdateProgFill");
        const st = el("setUpdateStatus");
        if (wrap) wrap.style.display = "flex";
        const phase = String(msg.phase || "download");
        if (phase === "download") {
          const pct = Number(msg.percent);
          const dl = Number(msg.downloadedMb || 0).toFixed(1);
          const tot = Number(msg.totalMb || 0).toFixed(1);
          if (Number.isFinite(pct) && pct >= 0) {
            const clamped = Math.max(0, Math.min(100, Math.round(pct)));
            if (fill) { fill.classList.remove("upd-prog-indet"); fill.style.width = `${clamped}%`; }
            if (st) st.textContent = `Downloading release package... ${clamped}% (${dl} / ${tot} MB)`;
          } else {
            if (fill) fill.classList.add("upd-prog-indet");
            if (st) st.textContent = `Downloading release package... ${dl} MB`;
          }
        } else if (phase === "verify") {
          if (fill) fill.classList.add("upd-prog-indet");
          if (st) st.textContent = "Verifying SHA-256 checksum...";
        } else if (phase === "extract") {
          if (fill) fill.classList.add("upd-prog-indet");
          if (st) st.textContent = "Extracting package... Studio will restart automatically.";
        }
      } else if (msg.type === "updaterLog") {
        if (msg.line) {
          const box = el("impLog");
          if (box && el("importModal") && el("importModal").classList.contains("open")) {
            box.classList.add("show");
            box.textContent += msg.line + "\n";
            box.scrollTop = box.scrollHeight;
          }
          const st = el("setUpdateStatus");
          if (st) st.textContent = msg.line;
        }
)HTML";

  html += R"HTML(      } else if (msg.type === "presetsSyncDone") {
        setUpdaterBusy(false);
        setImportBusy(false);
        const st = el("setUpdateStatus");
        if (msg.ok) {
          const summary = (msg.newPresets > 0 || msg.updatedFiles > 0)
            ? `Presets updated: ${msg.newPresets || 0} new, ${msg.updatedFiles || 0} file(s) synced (${msg.totalPresets || 0} total).`
            : `All ${msg.totalPresets || 0} curated presets are already up to date.`;
          if (st) st.textContent = summary;
          if (el("impErr")) el("impErr").textContent = "";
          showToast(summary, "success");
        } else {
          const errMsg = msg.error || "Failed to sync presets from GitHub.";
          if (st) st.textContent = errMsg;
          if (el("impErr") && el("importModal") && el("importModal").classList.contains("open")) {
            el("impErr").textContent = errMsg;
          }
          showToast(errMsg, "error");
        }
      } else if (msg.type === "appUpdateCheckDone") {
        const isSilent = Boolean(msg.silent);
        if (!isSilent) setUpdaterBusy(false);
        const st = el("setUpdateStatus");
        const installBtn = el("setInstallAppUpdate");
        const gearBtn = el("btnSettings");
        const pillBtn = el("btnUpdatePill");
        if (!msg.ok) {
          pendingAppUpdate = null;
          if (installBtn) installBtn.style.display = "none";
          if (gearBtn) gearBtn.classList.remove("has-update");
          if (pillBtn) pillBtn.classList.add("is-hidden");
          if (!isSilent) {
            const errMsg = msg.error || "Failed to check for updates.";
            if (st) st.textContent = errMsg;
            showToast(errMsg, "error");
          }
        } else if (msg.updateAvailable && msg.assetUrl) {
          pendingAppUpdate = { assetUrl: msg.assetUrl, assetName: msg.assetName || "", sha256Url: msg.sha256Url || "", latestVersion: msg.latestVersion || "" };
          const mb = msg.assetSize ? ` (${(msg.assetSize / (1024 * 1024)).toFixed(1)} MB)` : "";
          if (st) st.textContent = `Update available: v${msg.latestVersion}${mb}. Click Install & restart to update automatically.`;
          if (installBtn) {
            installBtn.textContent = `Install v${msg.latestVersion} & restart`;
            installBtn.style.display = "inline-flex";
          }
          if (gearBtn) {
            gearBtn.classList.add("has-update");
            gearBtn.title = `Update available: v${msg.latestVersion} — click to open Settings`;
          }
          if (pillBtn) {
            pillBtn.textContent = `Update v${msg.latestVersion}`;
            pillBtn.classList.remove("is-hidden");
          }
          showToast(`New version v${msg.latestVersion} available! Open Settings -> Updates to install.`, "success");
        } else {
          pendingAppUpdate = null;
          if (installBtn) installBtn.style.display = "none";
          if (gearBtn) {
            gearBtn.classList.remove("has-update");
            gearBtn.title = "Shittim Chest Settings (Alt+D for DevTools)";
          }
          if (pillBtn) pillBtn.classList.add("is-hidden");
          const note = msg.notes === "No published GitHub release found yet."
            ? `Current version: v${msg.currentVersion || state.appVersion || "0.1.1"} (no GitHub release published yet).`
            : `You are on the latest version (v${msg.currentVersion || state.appVersion || "0.1.1"}).`;
          if (st) st.textContent = note;
          if (!isSilent) showToast(note, "info");
        }
      } else if (msg.type === "appUpdateInstallError") {
        setUpdaterBusy(false);
        const errMsg = msg.error || "Failed to install update.";
        if (el("setUpdateStatus")) el("setUpdateStatus").textContent = errMsg;
        showToast(errMsg, "error");
      } else if (msg.type === "importLog") {
        if (msg.line) {
          const box = el("impLog");
          box.classList.add("show");
          box.textContent += msg.line + "\n";
          box.scrollTop = box.scrollHeight;
        }
      } else if (msg.type === "modalError") {
        if (msg.modal === "export") el("expErr").textContent = msg.error || "Export failed.";
        if (msg.modal === "import") { setImportBusy(false); el("impErr").textContent = msg.error || "Import failed."; }
        if (msg.modal === "delete") el("delErr").textContent = msg.error || "Delete failed.";
      } else if (msg.type === "modalSuccess") {
        if (msg.modal === "export" || msg.openDir) closeModal("exportModal");
        if (msg.modal === "import") { setImportBusy(false); closeModal("importModal"); }
        if (msg.modal === "delete") closeModal("deleteModal");
        if (msg.message) showToast(msg.message, "success", msg.actionPath || msg.openDir || "");
      } else if (msg.type === "toast") {
        if (msg.message) showToast(msg.message, msg.kind || "info", msg.actionPath || "");
      }
    });
  }

  // Click-to-edit any slider numeric value
  document.addEventListener("click", (e) => {
    const valEl = e.target && e.target.closest ? e.target.closest(".prop-val, .dt-val") : null;
    if (!valEl || valEl.dataset.editing === "1") return;
    let node = valEl.parentElement;
    let range = null;
    for (let i = 0; i < 4 && node; i++, node = node.parentElement) {
      const ranges = node.querySelectorAll('input[type="range"]');
      if (ranges.length === 1) { range = ranges[0]; break; }
    }
    if (!range || range.disabled) return;
    e.preventDefault();
    e.stopPropagation();

    const labelText = (valEl.textContent || "").trim();
    const isPercent = /%\s*$/.test(labelText) && Number(range.max) <= 1.05;
    const cur = Number(range.value);

    const inp = document.createElement("input");
    inp.type = "text";
    inp.inputMode = "decimal";
    inp.className = "inline-val-input";
    inp.value = isPercent
      ? String(Math.round(cur * 100))
      : (Number.isFinite(cur) ? String(cur) : "");

    valEl.dataset.editing = "1";
    valEl.style.display = "none";
    valEl.insertAdjacentElement("afterend", inp);
    inp.focus();
    inp.select();

    let finished = false;
    const finish = (commit) => {
      if (finished) return;
      finished = true;
      if (commit) {
        const cleaned = inp.value.trim().replace(",", ".").replace(/[^\d.eE+-]/g, "");
        let num = Number(cleaned);
        if (cleaned !== "" && Number.isFinite(num)) {
          if (isPercent) num = num / 100;
          const mn = Number(range.min);
          const mx = Number(range.max);
          if (range.min !== "" && Number.isFinite(mn) && num < mn) num = mn;
          if (range.max !== "" && Number.isFinite(mx) && num > mx) num = mx;
          range.value = String(num);
          range.dispatchEvent(new Event("input", { bubbles: true }));
          range.dispatchEvent(new Event("change", { bubbles: true }));
        }
      }
      inp.remove();
      valEl.style.display = "";
      delete valEl.dataset.editing;
    };

    inp.addEventListener("keydown", (ke) => {
      if (ke.key === "Enter") { ke.preventDefault(); ke.stopPropagation(); finish(true); }
      else if (ke.key === "Escape") { ke.preventDefault(); ke.stopPropagation(); finish(false); }
      else { ke.stopPropagation(); }
    });
    inp.addEventListener("blur", () => finish(true));
  });

)HTML";

  html += R"HTML(  // Authentic Blue Archive Click FX (official ba-click-fx WebGL2 + Unity Bloom from Spine player)
  const ShittimClickFx = (() => {
    const host = el("ba-click-fx-host");
    if (!host) return { setEnabled() {}, setNativeMode() {}, clear() {} };

    let BAClickFXCtor = null;
    let loadingModule = false;
    let baClickFx = null;
    let enabled = state.clickFxEnabled !== false;
    let nativeMode = (window.chrome && window.chrome.webview) ? null : false;
    let isHostIdleHidden = true;
    const activePointers = new Set();
    const splines = new Map();

    const setHostIdleHidden = (hidden) => {
      const next = Boolean(hidden);
      const vis = next ? "hidden" : "visible";
      if (host.style.visibility !== vis) host.style.visibility = vis;
      const overlayRoot = baClickFx && baClickFx.overlayRoot;
      if (overlayRoot && overlayRoot.style.visibility !== vis) {
        overlayRoot.style.visibility = vis;
      }
      isHostIdleHidden = next;
    };

    const resize = () => {
      if (!baClickFx) return;
      const w = Math.max(1, Math.round(window.innerWidth || 1));
      const h = Math.max(1, Math.round(window.innerHeight || 1));
      const dpr = Math.min(4, Math.max(1, window.devicePixelRatio || 1));
      baClickFx.resize(w, h, dpr);
    };

    const clearActivePointers = () => {
      if (activePointers.size === 0 && splines.size === 0) return;
      if (baClickFx) {
        for (const id of activePointers) {
          baClickFx.pointerUp(id);
        }
      }
      activePointers.clear();
      splines.clear();
      if (!baClickFx || (baClickFx.animationFrame === null && !baClickFx._hasVisibleEffects?.())) {
        setHostIdleHidden(true);
      }
    };

    const destroy = () => {
      clearActivePointers();
      if (baClickFx) {
        try { baClickFx.destroy(); } catch (_) {}
        baClickFx = null;
      }
      setHostIdleHidden(true);
    };

    const mountInstance = () => {
      if (!BAClickFXCtor || !enabled) return;
      destroy();
      try {
        const instance = new BAClickFXCtor({
          target: host,
          inputSource: "manual",
          themeColor: "#4ca7ff",
          themeColorMode: "relative-oklch",
          outputCompositing: "browser-overlay",
          hostCompositing: "source-over",
          hostCompositingSurface: "dom-backdrop",
          effectBackend: "webgl2",
          bloomBackend: "webgl2",
          maxDpr: 4,
          clickEnabled: true,
          trailEnabled: true,
        });
        instance.setFxParam("bloom.intensity", 1.9);
        instance.setFxParam("bloom.resolutionScale", 0.5);
        instance.setFxParam("bloom.diffusion", 7);
        instance.setFxParam("trail.geometryWidth", 5.2);
        instance.setFxParam("trail.width", 5.2);
        const origOnFrame = instance._onFrame;
        if (typeof origOnFrame === "function") {
          instance._onFrame = (timestamp) => {
            if (instance.destroyed || instance.paused) {
              origOnFrame(timestamp);
              if (!instance.destroyed) setHostIdleHidden(true);
              return;
            }
            origOnFrame(timestamp);
            if (
              !instance.destroyed &&
              activePointers.size === 0 &&
              instance.animationFrame === null &&
              !instance._hasVisibleEffects?.()
            ) {
              setHostIdleHidden(true);
            }
          };
        }
        baClickFx = instance;
        resize();
        if (!instance._hasVisibleEffects?.()) setHostIdleHidden(true);
      } catch (err) {
        console.warn("[shittim-click-fx] init failed:", err);
        destroy();
      }
    };

    const ensureLoaded = () => {
      if (!enabled || nativeMode !== false) return;
      if (BAClickFXCtor) {
        if (!baClickFx) mountInstance();
        return;
      }
      if (loadingModule) return;
      loadingModule = true;
      import("https://ba-studio.local/__ui/shittim/ba-click-fx.js?v=0.1.1-p6")
        .then((mod) => {
          loadingModule = false;
          if (mod && mod.BAClickFX) {
            BAClickFXCtor = mod.BAClickFX;
            if (enabled) mountInstance();
          }
        })
        .catch((err) => {
          loadingModule = false;
          console.warn("[shittim-click-fx] failed to load ba-click-fx.js:", err);
        });
    };

    const pushSmoothedTrailPoint = (pointerId, x, y) => {
      if (!baClickFx) return;
      const st = splines.get(pointerId);
      if (!st) {
        splines.set(pointerId, { prevX: x, prevY: y, midX: x, midY: y });
        baClickFx.pointerMove({ x, y, pointerId });
        return;
      }
      const dist = Math.hypot(x - st.prevX, y - st.prevY);
      if (dist < 1.5) return;
      baClickFx.pointerMove({ x, y, pointerId });
      st.prevX = x;
      st.prevY = y;
      st.midX = x;
      st.midY = y;
    };

    const setNativeMode = (active) => {
      const next = Boolean(active);
      if (nativeMode === next) return;
      nativeMode = next;
      if (nativeMode) {
        destroy();
        post({ type: "setClickFx", enabled });
      } else if (enabled) {
        ensureLoaded();
      }
    };

    const setEnabled = (on) => {
      enabled = Boolean(on);
      if (nativeMode !== false) {
        if (!enabled) clearActivePointers();
        return;
      }
      if (!enabled) {
        clearActivePointers();
        if (baClickFx) baClickFx.setPaused(true, { clear: true });
        setHostIdleHidden(true);
      } else {
        if (!baClickFx) {
          ensureLoaded();
        } else {
          baClickFx.setPaused(false, { clear: false });
          resize();
        }
      }
    };

    window.addEventListener("resize", resize);
    window.addEventListener("pointerdown", (e) => {
      if (nativeMode !== false || !enabled || !baClickFx || (e.button !== undefined && e.button !== 0)) return;
      if (!Number.isFinite(e.clientX) || !Number.isFinite(e.clientY)) return;
      if (isHostIdleHidden) setHostIdleHidden(false);
      baClickFx.pointerDown({ x: e.clientX, y: e.clientY, pointerId: e.pointerId });
      activePointers.add(e.pointerId);
      splines.set(e.pointerId, { prevX: e.clientX, prevY: e.clientY, midX: e.clientX, midY: e.clientY });
    }, true);
    window.addEventListener("pointermove", (e) => {
      if (nativeMode !== false || !enabled || !baClickFx || !activePointers.has(e.pointerId)) return;
      if (isHostIdleHidden) setHostIdleHidden(false);
      const coalesced = typeof e.getCoalescedEvents === "function" ? e.getCoalescedEvents() : null;
      const samples = coalesced && coalesced.length > 0 ? coalesced : [e];
      for (let i = 0; i < samples.length; i++) {
        const pt = samples[i];
        if (!Number.isFinite(pt.clientX) || !Number.isFinite(pt.clientY)) continue;
        pushSmoothedTrailPoint(e.pointerId, pt.clientX, pt.clientY);
      }
    }, true);
    const endPointer = (e) => {
      if (!activePointers.has(e.pointerId)) return;
      const st = splines.get(e.pointerId);
      if (baClickFx && st && Math.hypot(st.prevX - st.midX, st.prevY - st.midY) >= 1.5) {
        baClickFx.pointerMove({ x: st.prevX, y: st.prevY, pointerId: e.pointerId });
      }
      splines.delete(e.pointerId);
      if (baClickFx) baClickFx.pointerUp(e.pointerId);
      activePointers.delete(e.pointerId);
      if (activePointers.size === 0 && (!baClickFx || (baClickFx.animationFrame === null && !baClickFx._hasVisibleEffects?.()))) {
        setHostIdleHidden(true);
      }
    };
    window.addEventListener("pointerup", endPointer, true);
    window.addEventListener("pointercancel", endPointer, true);
    window.addEventListener("blur", clearActivePointers);

    if (enabled && nativeMode === false) ensureLoaded();
    return { setEnabled, setNativeMode, clear: clearActivePointers };
  })();
  window.ShittimClickFx = ShittimClickFx;

  applyTheme(state.theme, false);
  updateLiveToggleUi();
  post({ type: "uiReady" });
})();
</script>
</body>
</html>
)HTML";

  return html;
}
