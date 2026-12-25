//#region src/engine-render-state.js
var e = 0, t = null, n = null, r = null;
function i(i, a, o, s) {
	e = i, t = a, n = o, r = s;
}
//#endregion
//#region src/engine-shared.js
var a = "baclickfxbackendchange", o = "baclickfxeffectbackendchange", s = 2 ** 53 - 1, c = Object.freeze({
	negative: "negative",
	positive: "positive"
});
function l(e, t) {
	return Number.isFinite(e) && e > 0 ? e : t;
}
function u(e) {
	if (typeof cancelAnimationFrame == "function") {
		cancelAnimationFrame(e);
		return;
	}
	clearTimeout(e);
}
function d(e) {
	let t = String(e ?? "auto").trim().toLowerCase(), n = t ? t.split(/\s+/) : ["auto"], r = {
		allowX: !1,
		allowY: !1,
		allowPinch: !1,
		xDirections: /* @__PURE__ */ new Set(),
		yDirections: /* @__PURE__ */ new Set(),
		blockAll: !1,
		requiresShim: !0
	}, i = () => {
		r.allowX = !0, r.allowY = !0, r.xDirections.add(c.negative), r.xDirections.add(c.positive), r.yDirections.add(c.negative), r.yDirections.add(c.positive);
	};
	if (n.includes("auto") || n.includes("manipulation")) return i(), r.allowPinch = !0, r.requiresShim = !1, r;
	if (n.includes("none")) return r.blockAll = !0, r;
	let a = !1;
	for (let e of n) if (e === "pinch-zoom") r.allowPinch = !0, a = !0;
	else if (e === "pan-x") r.allowX = !0, r.xDirections.add(c.negative), r.xDirections.add(c.positive), a = !0;
	else if (e === "pan-y") r.allowY = !0, r.yDirections.add(c.negative), r.yDirections.add(c.positive), a = !0;
	else if (e === "pan-left" || e === "pan-right") r.allowX = !0, r.xDirections.add(e === "pan-left" ? c.positive : c.negative), a = !0;
	else if (e === "pan-up" || e === "pan-down") r.allowY = !0, r.yDirections.add(e === "pan-up" ? c.positive : c.negative), a = !0;
	else {
		a = !1;
		break;
	}
	return a ? (r.requiresShim = r.blockAll || !r.allowX || !r.allowY || !r.allowPinch || r.xDirections.size < 2 || r.yDirections.size < 2, r) : (i(), r.allowPinch = !0, r.requiresShim = !1, r);
}
function f(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
function p(e) {
	return f(e, 0, 1);
}
function m(e, t) {
	let n = e * t;
	return Number.isFinite(n) ? n : s;
}
function h(e, t, n) {
	return e + (t - e) * n;
}
function g(e, t) {
	return Math.hypot(t.x - e.x, t.y - e.y);
}
function _(e) {
	return typeof OffscreenCanvas < "u" && e instanceof OffscreenCanvas;
}
function v(e) {
	return e ? typeof HTMLCanvasElement < "u" && e instanceof HTMLCanvasElement || _(e) ? !0 : e?.tagName?.toLowerCase?.() === "canvas" : !1;
}
function y(e = 300, t = 150) {
	if (typeof document < "u" && typeof document.createElement == "function") {
		let e = document.createElement("canvas");
		return e.setAttribute?.("aria-hidden", "true"), e;
	}
	return typeof OffscreenCanvas < "u" ? new OffscreenCanvas(e, t) : null;
}
function b(e, t, n = "2147483647", r = "plus-lighter") {
	e?.style && (e.style.position = t ? "fixed" : "absolute", e.style.inset = "0", e.style.width = "100%", e.style.height = "100%", e.style.pointerEvents = "none", e.style.zIndex = n, e.style.mixBlendMode = r);
}
function x(e, t, n) {
	return {
		x: e,
		y: t,
		bornAt: n
	};
}
function S(e) {
	w(e.trailFrameData), e.pointsVersion = (e.pointsVersion ?? 0) + 1, e.trailFrameData = null, e.trailFrameCache = null;
}
function C(e) {
	if (e?.canvasGradientCache) {
		for (let t of e.canvasGradientCache) t.segments.clear(), t.caps.clear(), t.context = null, t.signature = null;
		e.canvasGradientCache.length = 0;
	}
}
function w(e) {
	for (let t of e?.meshCache?.values() ?? []) C(t);
}
//#endregion
//#region src/bloom-color-space.js
var T = 65504, E = 65472;
function D(e) {
	return Math.expm1((Number.isFinite(e) ? Math.max(0, e) : 0) / 10 * Math.LN2);
}
function O(e) {
	let t = Math.max(0, e);
	return t <= .04045 ? t / 12.92 : t < 1 ? ((t + .055) / 1.055) ** 2.4 : t ** 2.2;
}
function k(e = E) {
	return Math.min(T, O(Number.isFinite(e) ? e : E));
}
function A(e) {
	let t = Math.max(0, Math.min(1, e));
	return t <= .0031308 ? t * 12.92 : 1.055 * t ** (1 / 2.4) - .055;
}
//#endregion
//#region src/overlay-compositing.js
var j = Object.freeze(["coverage", "visual-max"]), M = Object.freeze(["none", "bright-core"]), ee = .35;
function N(e) {
	return Math.max(0, Math.min(1, Number(e) || 0));
}
function P(e, t, n) {
	let r = N((n - e) / (t - e));
	return r * r * (3 - 2 * r);
}
function F(e) {
	return j.includes(e);
}
function te(e, t = "coverage") {
	return F(e) ? e : t;
}
function ne(e) {
	return M.includes(e);
}
function re(e, t = "none") {
	return ne(e) ? e : t;
}
function ie(e, t, n = 1) {
	let r = N(t);
	if (r <= 1e-6) return [
		0,
		0,
		0
	];
	let i = [
		0,
		1,
		2
	].map((t) => Math.min(r, Math.max(0, Number(e?.[t]) || 0))), a = Math.max(...i);
	if (a <= 1e-6) return i;
	let o = Math.max(N(n), 1e-6), s = N(r / o), c = a / o, l = ee * (P(.25, .75, c / Math.max(s, 1e-6)) * P(.03125, .25, c));
	return i.map((e) => e + (a - e) * l);
}
function ae(e, t = "none", n = 1) {
	if (t !== "bright-core" || !e?.data) return e;
	let r = e.data;
	for (let e = 0; e + 3 < r.length; e += 4) {
		let t = r[e + 3] / 255;
		if (t <= 1e-6) continue;
		let i = ie([
			r[e] / 255 * t,
			r[e + 1] / 255 * t,
			r[e + 2] / 255 * t
		], t, n);
		r[e] = Math.round(i[0] / t * 255), r[e + 1] = Math.round(i[1] / t * 255), r[e + 2] = Math.round(i[2] / t * 255);
	}
	return e;
}
function oe(e, t = null, n = null, r = 1, i = "coverage", a = "lighter") {
	if (i !== "visual-max" || !e?.data || !Number.isFinite(e.width) || !Number.isFinite(e.height)) return e;
	let o = e.data, s = Math.max(0, Math.min(1, Number(r) || 0));
	for (let e = 0; e + 3 < o.length; e += 4) {
		let r = o[e + 3] / 255, i = t?.[e + 3] === void 0 ? r : t[e + 3] / 255, c;
		c = n?.[e + 3] === void 0 ? a === "source-over" ? i >= 1 ? 0 : Math.max(0, Math.min(1, (r - i) / Math.max(1 - i, 1e-6))) : Math.max(0, r - i) : n[e + 3] / 255;
		let l = Math.min(Math.max(i, c), s);
		if (l <= 1e-5) {
			o[e] = 0, o[e + 1] = 0, o[e + 2] = 0, o[e + 3] = 0;
			continue;
		}
		let u = [
			o[e] / 255 * r,
			o[e + 1] / 255 * r,
			o[e + 2] / 255 * r
		], d = Math.max(...u), f = Math.min(1, l / Math.max(d, 1e-6));
		o[e] = Math.round(u[0] * f / l * 255), o[e + 1] = Math.round(u[1] * f / l * 255), o[e + 2] = Math.round(u[2] * f / l * 255), o[e + 3] = Math.round(l * 255);
	}
	return e;
}
//#endregion
//#region node_modules/fflate/esm/browser.js
var I = Uint8Array, se = Uint16Array, ce = Int32Array, le = new I([
	0,
	0,
	0,
	0,
	0,
	0,
	0,
	0,
	1,
	1,
	1,
	1,
	2,
	2,
	2,
	2,
	3,
	3,
	3,
	3,
	4,
	4,
	4,
	4,
	5,
	5,
	5,
	5,
	0,
	0,
	0,
	0
]), ue = new I([
	0,
	0,
	0,
	0,
	1,
	1,
	2,
	2,
	3,
	3,
	4,
	4,
	5,
	5,
	6,
	6,
	7,
	7,
	8,
	8,
	9,
	9,
	10,
	10,
	11,
	11,
	12,
	12,
	13,
	13,
	0,
	0
]), de = new I([
	16,
	17,
	18,
	0,
	8,
	7,
	9,
	6,
	10,
	5,
	11,
	4,
	12,
	3,
	13,
	2,
	14,
	1,
	15
]), fe = function(e, t) {
	for (var n = new se(31), r = 0; r < 31; ++r) n[r] = t += 1 << e[r - 1];
	for (var i = new ce(n[30]), r = 1; r < 30; ++r) for (var a = n[r]; a < n[r + 1]; ++a) i[a] = a - n[r] << 5 | r;
	return {
		b: n,
		r: i
	};
}, pe = fe(le, 2), me = pe.b, he = pe.r;
me[28] = 258, he[258] = 28;
var ge = fe(ue, 0), _e = ge.b;
ge.r;
for (var ve = new se(32768), L = 0; L < 32768; ++L) {
	var ye = (L & 43690) >> 1 | (L & 21845) << 1;
	ye = (ye & 52428) >> 2 | (ye & 13107) << 2, ye = (ye & 61680) >> 4 | (ye & 3855) << 4, ve[L] = ((ye & 65280) >> 8 | (ye & 255) << 8) >> 1;
}
for (var be = (function(e, t, n) {
	for (var r = e.length, i = 0, a = new se(t); i < r; ++i) e[i] && ++a[e[i] - 1];
	var o = new se(t);
	for (i = 1; i < t; ++i) o[i] = o[i - 1] + a[i - 1] << 1;
	var s;
	if (n) {
		s = new se(1 << t);
		var c = 15 - t;
		for (i = 0; i < r; ++i) if (e[i]) for (var l = i << 4 | e[i], u = t - e[i], d = o[e[i] - 1]++ << u, f = d | (1 << u) - 1; d <= f; ++d) s[ve[d] >> c] = l;
	} else for (s = new se(r), i = 0; i < r; ++i) e[i] && (s[i] = ve[o[e[i] - 1]++] >> 15 - e[i]);
	return s;
}), xe = new I(288), L = 0; L < 144; ++L) xe[L] = 8;
for (var L = 144; L < 256; ++L) xe[L] = 9;
for (var L = 256; L < 280; ++L) xe[L] = 7;
for (var L = 280; L < 288; ++L) xe[L] = 8;
for (var Se = new I(32), L = 0; L < 32; ++L) Se[L] = 5;
var Ce = /*#__PURE__*/ be(xe, 9, 1), we = /*#__PURE__*/ be(Se, 5, 1), Te = function(e) {
	for (var t = e[0], n = 1; n < e.length; ++n) e[n] > t && (t = e[n]);
	return t;
}, Ee = function(e, t, n) {
	var r = t / 8 | 0;
	return (e[r] | e[r + 1] << 8) >> (t & 7) & n;
}, De = function(e, t) {
	var n = t / 8 | 0;
	return (e[n] | e[n + 1] << 8 | e[n + 2] << 16) >> (t & 7);
}, Oe = function(e) {
	return (e + 7) / 8 | 0;
}, ke = function(e, t, n) {
	return (t == null || t < 0) && (t = 0), (n == null || n > e.length) && (n = e.length), new I(e.subarray(t, n));
}, Ae = [
	"unexpected EOF",
	"invalid block type",
	"invalid length/literal",
	"invalid distance",
	"stream finished",
	"no stream handler",
	,
	"no callback",
	"invalid UTF-8 data",
	"extra field too long",
	"date not in range 1980-2099",
	"filename too long",
	"stream finishing",
	"invalid zip data"
], je = function(e, t, n) {
	var r = Error(t || Ae[e]);
	if (r.code = e, Error.captureStackTrace && Error.captureStackTrace(r, je), !n) throw r;
	return r;
}, Me = function(e, t, n, r) {
	var i = e.length, a = r ? r.length : 0;
	if (!i || t.f && !t.l) return n || new I(0);
	var o = !n, s = o || t.i != 2, c = t.i;
	o && (n = new I(i * 3));
	var l = function(e) {
		var t = n.length;
		if (e > t) {
			var r = new I(Math.max(t * 2, e));
			r.set(n), n = r;
		}
	}, u = t.f || 0, d = t.p || 0, f = t.b || 0, p = t.l, m = t.d, h = t.m, g = t.n, _ = i * 8;
	do {
		if (!p) {
			u = Ee(e, d, 1);
			var v = Ee(e, d + 1, 3);
			if (d += 3, !v) {
				var y = Oe(d) + 4, b = e[y - 4] | e[y - 3] << 8, x = y + b;
				if (x > i) {
					c && je(0);
					break;
				}
				s && l(f + b), n.set(e.subarray(y, x), f), t.b = f += b, t.p = d = x * 8, t.f = u;
				continue;
			}
			if (v == 1) p = Ce, m = we, h = 9, g = 5;
			else if (v == 2) {
				var S = Ee(e, d, 31) + 257, C = Ee(e, d + 10, 15) + 4, w = S + Ee(e, d + 5, 31) + 1;
				d += 14;
				for (var T = new I(w), E = new I(19), D = 0; D < C; ++D) E[de[D]] = Ee(e, d + D * 3, 7);
				d += C * 3;
				for (var O = Te(E), k = (1 << O) - 1, A = be(E, O, 1), D = 0; D < w;) {
					var j = A[Ee(e, d, k)];
					d += j & 15;
					var y = j >> 4;
					if (y < 16) T[D++] = y;
					else {
						var M = 0, ee = 0;
						for (y == 16 ? (ee = 3 + Ee(e, d, 3), d += 2, M = T[D - 1]) : y == 17 ? (ee = 3 + Ee(e, d, 7), d += 3) : y == 18 && (ee = 11 + Ee(e, d, 127), d += 7); ee--;) T[D++] = M;
					}
				}
				var N = T.subarray(0, S), P = T.subarray(S);
				h = Te(N), g = Te(P), p = be(N, h, 1), m = be(P, g, 1);
			} else je(1);
			if (d > _) {
				c && je(0);
				break;
			}
		}
		s && l(f + 131072);
		for (var F = (1 << h) - 1, te = (1 << g) - 1, ne = d;; ne = d) {
			var M = p[De(e, d) & F], re = M >> 4;
			if (d += M & 15, d > _) {
				c && je(0);
				break;
			}
			if (M || je(2), re < 256) n[f++] = re;
			else if (re == 256) {
				ne = d, p = null;
				break;
			} else {
				var ie = re - 254;
				if (re > 264) {
					var D = re - 257, ae = le[D];
					ie = Ee(e, d, (1 << ae) - 1) + me[D], d += ae;
				}
				var oe = m[De(e, d) & te], se = oe >> 4;
				oe || je(3), d += oe & 15;
				var P = _e[se];
				if (se > 3) {
					var ae = ue[se];
					P += De(e, d) & (1 << ae) - 1, d += ae;
				}
				if (d > _) {
					c && je(0);
					break;
				}
				s && l(f + 131072);
				var ce = f + ie;
				if (f < P) {
					var fe = a - P, pe = Math.min(P, ce);
					for (fe + f < 0 && je(3); f < pe; ++f) n[f] = r[fe + f];
				}
				for (; f < ce; ++f) n[f] = n[f - P];
			}
		}
		t.l = p, t.p = ne, t.b = f, t.f = u, p && (u = 1, t.m = h, t.d = m, t.n = g);
	} while (!u);
	return f != n.length && o ? ke(n, 0, f) : n.subarray(0, f);
}, Ne = /*#__PURE__*/ new I(0);
function Pe(e, t) {
	return Me(e, { i: 2 }, t && t.out, t && t.dictionary);
}
var Fe = typeof TextDecoder < "u" && /*#__PURE__*/ new TextDecoder();
try {
	Fe.decode(Ne, { stream: !0 });
} catch {}
var Ie = ["zEyFsUIxELwkm5nn7voV914pgSIog4pghyqI3upT5ENOJgKtHNGcH5wFcBw4QZIEfN8zKN1FTBggiZAUaFr0I77G4GvmQIimQJIgDJXv0XwTUdYya3xPVSX6hmZ8/WG1weGI8zE4XzgQYvWHry/0na5KTXOSGMfR1rLkyhKt2aPIeJ6h1DT4/sL6D+cdzi+yywK46uvL45xzLyySMMEygRdCUtKUTIKEvj/hwUOShs3y2iBBsk29KT4VirtL6pJ6ZvG6t/hg06m7u7t7386Gnff/3Ht5dU/m9/nec7/HbqM2Fm9bWZFROcpWVvDfNha1ZQNscR/3TU4O30v79tq2LQroINjI7dpay72cTqH7ODbYsYkaW3+qbTjHNkzJmDWD/+BHfhlk05q5XJAbobPKWZHprtw735aU2vLBtqrKjq2xU6ZookbnL/ynmpm/UBDkx9qJtrraxuM2OsD2LsQ6k9kRzUVodmgnmZkm0kNyuhpsGRS1w0famlNs3X/bKQ2IW5QbN9ima+0NN2Q032KbmmzjRvdLZGedb884044dZ6ur7KDBGGsiPSWzI+a7FHg/z3dJsdq+rWRlmOzOUpArkR6Gq+FbYrStneRCRWfJImlsNPfca5973n7+sU0mbaolI5WyyRb7+ef8Ug/s06ar7dr1ds487hi8ckYVl2pBvstjcD5tewNXa2UlO9tlpOh4U1Ao5TFTFpXRp9jEKM4Nh2rT9bp7rzz3tL73jnz3rSR/lqMtfVMpOfr/8ssv8uWX+t77+sgR3bHVrl1t58wm2vS5faSk2JAOn50zW7VSspOdbYuOt+UxO/oUTYzS+XOldpJpbNRZ52tzs9y2XV9+XlItI1MpTbXoay/J08/qpk0yZ7Y0NZmGc3T5SlJp6k8T9EcMsyXFNhIJmZqMftu2HKFkikuVFtv4UFsz1p57np0/Vzni8EF59un/8OJYh2/m0ceRtctXypLFaNpJE+zwEaZfP0HTp4myVx98zZ9rHrtycjhFuWBpsamMS3yoqR3vPF+yTLdu0+detsmf26YPastBn38uDz4kzTebJYtdVXDlygrp188Ul0qkp6KG5p864j9JDT9Gck1OrpSVKRmsqMJVvDVz5smWbXLPnfLEY/rxR2ThbHLxzdfy5uvy2CO6ZZuSfXfEeKmd4LJZXm4K8mkuZCtDCiK5tqzMVFRJ/emuL5YsVYxtahLYF16clUrxT22+SWfNkDVr3b1qJ1hEeveiPikVdIY4q9sEq12Q/QYIgolqW3+6XbIUSxVjky0XhSQ++5Ts3G3WrNU5Fysh1YwR1AYNlN69ND8fQfEOR72mZGXSZcFb7TdAK0dpolobzqCk9e679L23rZe1KSz9GllpusbMudg0TJGaMSYxSgYN1LIByGKp/NXSklDtXeiCrtqnJFiKSxS50Fm37dCXX6K2V2Lme+/JgYPS/D8U/59sPNEU5Gp2jrayqJ1APXRoZ7t0M31KpKIymIlXsmaNInhTszzxtLz80oZUClnEOULXr1Nvpik/0fV4aalBrYPLy3HcnSFD7yNYVCR9Sgya9afLnHlmzRrZuRM1k2y5NJVCU/ftQyptZsIFlpZijKAW8UPe3d1rKmcVFZnYYHGap7o4MXPnTv38c8y8LJUy338v+/YFJ10l1CQoTsLTgkLuS9KF0eSVs9Nl6WZFbKibwzhPzd92u7z8siSTNxLh2+8I46LpeoylYjU+zOnk99a2GWGpaWaGieQKNVNQaGJDtbJCL5qtDVO06TpENqVSNKkbBQwEKjNRI3V1Jj5MYkMMIr7TM/zAREcjOaH8CMbU1tqLZgsijz6myeRm7pVqQUruvsssWWrq6iQ+zMSGCCKRnuiEXdbaS4mfvahpceGxqqutpf4VwU1bhXZG0FcdFYigIDhnNoGRUI0NoZbQDNNVvKyEWZTXi7vjAD6477dsoq4YmPdwRwbCC8/yG2VgIlJV7USKTnAiWR2POpc6mrxeEh3E3d1BOLl8hQQRwFTL/b65jok0biQSOetcU1Ut8eGm6AST1fE3fzVmIxNG8nqZ6CDnAGai8+ADgAaRcKnDh1AwZ50rVdUmPlwII5/rYFGbH4M/1ACOoUOQ0UEuGEIiGC+lLKO0lEkmBTVK4qxztXaSxodrWSlqktVV2mdK6zbfOmes5nVPOzOa1Ies4ckhV+HPuy1A69WfoYmTsUX6FJusrl+5jsswed0l2v+YJ7CrVv6e8cM+4+B66ZVaf4ZNnGz6FHMuln7KoXQHxZzX3UT7H/MBds9u60EL+P3PcuCIY2fNdOdWjFBwP6Bw4L0w/yl+r+OCj/Z3+yv44KX0++9/VzNeTS67xKBWPwk18XNJUPMN9RYh8b7rkk17auxfvkLmyQsvyvdfv4AJt92OhwwTwx2JhLLMi+Db64ThKSkqFg9K7VhfGyvF7wUUXnYevoyCGx2J0VJfbzg9OtDkRQj+ZRS4BWFwNCKxuMT+ZWrHGhQefAj8dXCSeOCAgjMo6uulYoSJDhRwP2SeQyG9BFHQWFyJgWXhFZgqb6RSpENR8LhLE3gYJm5GtX4KBcqJ3crzgACmzzDgzTfJc8+/F05/4TnZsgXcwrL+3DDvyvR+FNDXsykpluqT3NHTZygsKybV8kHoCFjOXbWCc4UaKCuT/EJmPr4dCXPDVzJHa/VJdro7F1w9bgK+Zye4gDdMoRIEhbKo5hcSAxvqQLojEKE4EWE9KTo3XM/+tU4nlNPXQUe9iAaFnK5uwbVtszdkP6e7yyz2MpYvvZRqoZu+wYEvv5ADDORr3YNnYp1j8wqYn7uc8+1MTncp6y8eFOz1LPmSN974HvbRRwEZ42ZiHWFLtNzkFUhmxkOelazO7lBwiorMYlRgv//+B5+1Y/jCxQpOXUXLBTySw7C9l5i9guTkokDxo0COwI3HKX6WJqwQc2AJkhGd6ZJ+p8tdpl++pewXRtnvi5KM/68vWlfzi5YYxm95OU9W6dL5dv9iEU9JRRXLwrWbBzXZ8n+/l/qiJVI5ijcAoBTkmy6dt4fjIj0AWfRSWWEA/Ro9CnX/AyDkNyBadLx26UxaN4Xu4MTwAuFEphDg9q3y2svWs1Q4OHG6zPKYiQ0GJ9TQ180EnNWJ4DU22LC8Vq1h9bO1U6lU6/BO45HWeKmbjVVV7oi8nmyKGz0l+ceJB6V2HOYbWA+2BTx8BIqnspx1NqDw8oyeGNgmv+4D7go14Cwv8D17ySwK7XxyERGO9grq8fBGuhoFNhf9mH+colA7zvWUxzWNG4+TIHBaA1zA06+sy8O+Ix6m/diTjRvpN8h7b8NmEXx608n0qQa7ehdSzJdyqEcEKU/J+TM1gMkWwE6+nQEpFTN9Kj7L8DistM1gjGxIzzEUCAZcz5/p2Eef1DRu/H6006dqAP34WpMGXfCedZ3ucRoQ3KRxuphkyQ1Nyun1kxARRAqO6azkygyBot445pZdevzC9kiXpWDXwgXKlRn+HJeZucxtMax2oMSHkC+3dj0LmAdIMS9c4C6b+C8ogqT+FwcquxuUxoc45Iqrwln5ILt3g6j/nrrl+wXp7ykn8YjwxgjUgYNQBX7MAipnNZwDK7BUY6QHQTIq53A7/052rTp/nn94bJYXnocthH37LZ6L4f8O2EGsMB4ts/2CFij/JHatCpimigK1czeUukf1WEABzO8Je356QcNqRaUE9s47AYsBP/86gO4WHlRPzUxTLikBrD81gPLe+4HVNEtHwLLsKLaA0zXTUMjpStHSqu6btavlnrsA+6VSTGAlVEo9PpR2pmDO829X8d9LosqNOBD//QD3/SF+dLVUNxlEQPIddU6gGKGcm6iSQB3YD1XmstASQPWUeuTMNML8lECxYjwlyZ8DqB4kZlIDK5z478rNAdySnAnDJxnfneXYtm3b9szatm3btm3btm3zt998dTubO/d0z/4P5/b7VU46XalUKhklGDYfV4T34hf78oHC6nD4ke7NNzEczC+++RYxn09gmTl6xCjxNx6CTDlUSwl/MubkWogdYrW/HD0OIzEaxMMzsZfSS7asVMK1omakNHRGHQ7ZeOwwH2IJ4uNPdG+/g3J02IK9Z520wWfRRwAam/YqjrO26ourCrxRskfRRUbTPmjQfCbA5xdkGv36Mcrth+DbzAghM38U5IIDz4c6qKbMfAnGIPjvP9E4abw0TCvTzEOjt/OZhoUMjZPGZu7c+EMPPEYAx8fcxMmudx9Fj/pzMkpkhjpR37uPokT92bEPbOhMsHyVCYIvmcA6IIGjfQRqH08zzazYyCcfuysuDXMcl9amgIRtZkJtdoDYtsjr6s0wmswFFqxMsAGC6daB1O0loHGSCtNMk2aUjdJrr4QQuuNOIZi0bskSM1V0pMX2q64y5Ab2hdpmf4oEIyx6n3sBAoeAyoBpKipMMNwETz5nGgR+YF+HQN44OeuDU0IY8tg5s8Mc6dzeNVjf6Mgk23Q7bI/ASeAbrD/J+mCdJI81Omyg0YlJB1hxoE7Uq3HeYkL26yxGrGisiSzorAg2EYyO1BgiMMoSEyfCePt1hQjMHQJWc9No5zsu60ANCbwo7cfJYoKRihXuyKNCDBk5hh0HK8LYiO59AOSF2AUQ9un5mOyn2UyZQDNlkWksNI22Xw9O+JunBVEHVS5hdIQtoHz6LbYkyYeyWyFhHmnUVsktSAlGeiGXoeFmeMrJ0dBDvR9hVFE9pdjSJaPDbEhJLEkvw6wcQXhk2kItHnpRm7NQB9W8Hi7BEAnIMBFowJn7xJ+uTOphEgxmwK19USdqLZhgqEWeQw5hWpG3k/OT6gyN6O57nZDl5CB200PspzXgGDoMiQmyZbttdLAo5gi8KOZ8L8wHSzBInsymm0w1vN30mcETtN9hzAdKM1AaNtcFmgG8oNrxEpDbmMBlgv6VPn8iApcJcCqodcM9+og78Tj2y+QPZALmVAOsA8pY/InHkYmFhV4UhzE6QNTMEZAGWAvmcv2zX/eZBoE1Yl6HwBphD8WUJMWVe3SmHMfb9Y2UssmRR0CdqG/QyGW0v9lGymySeSqgZmsCo5gb6qfOk5spGk90vckVQzTrI9rX6KOPIXAIeDVpFDDXM00fvVp1AW9HO72l6S2NteOjRq9vgj7B/T6gRu033Sx9/Z6Rkn4cdyw0fX2jvc3WaPr6qeCOWxG4REALRnutPgI9ycroeQ/RnlVHwEvgEkEPvVpqDrVP312C7tm7m8AHQVOjZm7RJjq2JaWREm3MYw1RGetmzcow83ZZpYh8phzqlgTPOM27CnW1qWrIpqooO9MuEnSpGlqTyV7XBJ0VVyP1lZM9tNA5tkBOTj4fkzq2CWtVGMWcdD1maKvRTqL+d9u2KUqbBZlhJ9GOlnbutjuVVYvJOEZHoQ6gX35xl1/mjMawnAig2LpytH1o+bWU0rgh2+NYMcSNG+u7drXFvYNoW1GyQagfN9YZragw2kYOg63DlsmSmLeXoPWaBG1Uqw/RkiLJuAnBc1T+iuZGGTEEzgSMdirg1KAqtRbaSdDKWkBg7VelLVVhJm9hSONUbSvUwl788iudUZuqqUAfC1tXjjavRmncULN0wEmtqYqodtpGtGky4DgnAldV0CRHgG+boHE65hLoJ+obbZSUC7S7HKYx2cBow1gth263BQKXCTglaS1Ngz+g2cDWOH5FAv1Ky0gbhiB/o9t5R7dwgaVbZFOxcff0MyC/cEGaa7XKmnWffe4xLEfXFw3ViQLB9TeGfImAwCzoSjZFYlOzpeh6hXRdKAe4RL9ydJ1CurZlyFRI+CIIBg93HbqEddn7FhLUN8FzT60mYJqYYK0cAcHZBBWZgF9xOZp6ds7IVyO8T5nqBg4k/pD/GK2bOkYqUArUXJo6f0BTO7pHvqZWsm0JeeCiJW7MOD6WBUPT1JQL5Qqg2e4mFfBDUeDXJKhpiS4/QZI8Zw4OE+NDs+wn6GSBwK9J4FSmLhJwT4D1euttCTLsjKx0APoP6F//BPmtt3XV0R13Vn/+75zn/wrO+Zk7+BCWSzpADLdlvWmp9M989I989Pd89LfKFOUEcid2lFTgtabXdyXXpFT6ayH9Sy710D8bffTRarQm9E/m/08/ESjp/eDBrkMHW2igv2XUnXKSKyf4dU2CX/IFvDiCnyvD8pPaac5zo0e7HkqbRX+ymMwZXDn6YyH9oZB+X7nhOkebqUVu9FjXQ2lbRaDfFdJvcyijCv2mkH4bMxlGY8pE6gZE+GiYh77OR1/lIBY+ztO/DJTkZ4+y9ItC+nkh/ayQflpIPymkHxfSjwrph4X0g0L6fg5lkN/LR29bTD4/fu7xrgcVs0r6ViF9s5C+kUflhK8rFWdaUbyt7t6vFdJXC+kra6LuhRfZlaRrpaGX89FLZZFCxIv56PmkDKXg3N+1baPv5aHPFdJnjVqBK6XeQZ8ppE8rUPuDD+H1lZZ0d5yKKlA/FWN4NfRkPnoiHz0OevIpv9vObnqV1eexnOeP8vz889xuO/uqzx/WlbmyiGsP3KxTgrezW7iYDsTSEPTBQvpA6Pn7vhy6H/Tic1j5aujuNIVYspRNMf2JuzYEd+UJlGPcWUjvSDOcSNWy2XJ0xVRNkyht52vLtojeHqd5SnWkDr0th5IH3lxZDv09h/TBjeuDbkpR4uHMYuiNlT78lC9Hb8ihxCvo9cqC/DHajLOy62IhTuVKgV4n6o45yq9OHfTaHErifQ3o4QcM8dxnz6/m+RVXukMOdas24nOne4Qr5UIgXw1dIf8piy6X/5RFF2fF7RD6Fi1wY0bhXeY/7HcuyqE4APTCpHKeCrA1wQVrEpyfZA4KvGO4zmEpDfS8atRBVRFiM3hums+ktKICek4OpWXo2doN2WaKz63vwpgQeGvyTRGcJYEvQx30zGQjllK2z6frdyMF+QydBnrzDR+8eiVXIOIsZqd/qpAT8lXRKaAbrhMyq55QEOWFk2TFWWdKzRB6fGUd+9kw8qwv06dwA8cWF+hxae4k6qAqRZrgWAkocfsEUVQ5hh9VsyBrE4QJ6GiLvdff4vY7SOM2KZRAW7S0Ws1Roj5BDsQ08R56JFSGDJrPEPWfwzV9IrIGDR1mr0/tZdON/LRJ8eSLUtWhNmhCDkThLqEHZ+PmIxWiAnZQhszQJ2h/eaPVpfEob4cd8lXofmnhWgJXKWgYNfvma3Ba6n77mECVc5AXwha0t3aCnHekRVeKjXvynMvDOgpZrWAL3QP69JM1hMzEnu+uIjYmaX2Y57vq0iYlkXhjyqoiVFB3AZ1/tiHHPSiQyimgnWTlt5OJfAxERXdHmfDc9DxHz/PtNbk43w+ngT17EA14R55zY5kTf3vuevbwPPee59uELep3qb5XqbS1jlZTMQ83t/st54R++jkz3YCBcSmEbmZf8Omn8HkEbs5MLwGUyvmmUNlCzRbHNlvoJvycbHF7M4SCqNtvXPk6uzoukIceqkKosv9G4Y2uzpDu4oK8B60CffkFyI8faSZ2xLBSBXZ7bnp7vjwM8guhbxp/xjm+Wr9SaZlyFWj8OoY4EFkiQ7odv05Ei2UFSj5QBQcxC0NG9Bh3deLBHB+I5/PtcEQXafC0WKfl3GeeTlVq6LmZ2GnRnOwsBhOPiZAXmsmAM7W5zM+VfrL95ByH86wZGGbUzV/9JAjBdAm8aHqQxGHZNJA1i2FyAgWaYoVx5v4Wm7spky1540Cc47nJ2t/x3GfPaY0TvYlZLd0ZIvwKcVw4XsiD1JpP0Fi77nLzzX6fPVXAH8zdXQsF0DFQIRwD6riLC62o4IxylGZ0DUN6bgfioJGatlh5kBrkJJ0D03CmGff+zFwdyUX3GFUqDalaHJCTzPRoJOCsdrAEUA81JOc3OggqW6M07uX8HBP3zW5nEWz9qpVuzNhAucDGNbZSTQR9skIrArdqpZfAScDxdO+kXudFQV4onCWp5TC8QhSmQByLd9X5IylNjW23o9Dh2VM0bWFjC+1iFMeGDhsJ9U1bgDhw75ydbIJC6BOinxzld0oORiOlWS/aUXctuIkR7znEK3NcEghHG6J8ynhTwih3DNpBv/yy8p4GgoRyh6GtamKgGkJ2PYPbES2Tb6qINMcNGBQTAy5XtKj6TRF4BKJcz2iefjJD3PYUaqozBRC3VXnOp8SEKx8NGZxQ6zuedMIvWc4CZLPAros0sNn66EMIoJ7lSa7OPZNQ9M5Q8C7ReMuIyyrr2Y5JAvoDtQtLXINZV+X06DzxEiaDA13b6CmnRecxyg2ctSJaviq6BwcNXrReRjkorCHEc+721LEoeviR2o1O1PLX1TUgOLAhrYmglgQ4DwI/fqKTwCPw4VpRDdEYaWsgEOVWkjOkcMpz/WJD7jLFmyFxaTBHBdltE29B3q5O6fJJDPtLSyX+5N9e/zbD//e/Hz5eKv0P"];
function Le(e) {
	let t = globalThis.atob(e), n = new Uint8Array(t.length);
	for (let e = 0; e < t.length; e++) n[e] = t.charCodeAt(e);
	return n;
}
function Re(e) {
	let t = e.map(Le), n = t.reduce((e, t) => e + t.length, 0), r = new Uint8Array(n), i = 0;
	for (let e of t) r.set(e, i), i += e.length;
	return r;
}
function ze(e, t, n, r, i) {
	let a = (n * 512 + t) * 4;
	e[a] = r, e[a + 1] = i, e[a + 2] = r, e[a + 3] = 255;
}
function Be() {
	let e = Pe(Re(Ie)), t = /* @__PURE__ */ new Uint8Array(1048576), n = 0, r = 0, i = 0, a = 0;
	for (let o = 0; o < 512; o++) for (let s = o; s < 512; s++) {
		if (r === 0) {
			if (n + 2 >= e.length) throw Error("Circle_01 RLE 数据提前结束");
			r = e[n], i = e[n + 1], a = e[n + 2], n += 3;
		}
		ze(t, s, o, i, a), s !== o && ze(t, o, s, i, a), r--;
	}
	if (n !== e.length || r !== 0) throw Error("Circle_01 RLE 数据长度不匹配");
	return t;
}
function Ve(e) {
	let t = e / 255, n = t <= .04045 ? t / 12.92 : ((t + .055) / 1.055) ** 2.4;
	return Math.round(n * 255);
}
var R = Be();
function He(e) {
	if (typeof e != "function") return null;
	let t = e(), n = e(), r = e();
	t.width = 512, t.height = 512, n.width = 512, n.height = 512, r.width = 512, r.height = 512;
	let i = t.getContext("2d"), a = n.getContext("2d"), o = r.getContext("2d");
	if (!i || !a || !o || typeof i.createImageData != "function" || typeof a.createImageData != "function" || typeof o.createImageData != "function") return t.width = 0, t.height = 0, n.width = 0, n.height = 0, r.width = 0, r.height = 0, null;
	let s = i.createImageData(512, 512), c = a.createImageData(512, 512), l = o.createImageData(512, 512);
	for (let e = 0; e < R.length; e += 4) {
		let t = Ve(R[e]);
		s.data[e] = t, s.data[e + 1] = Ve(R[e + 1]), s.data[e + 2] = t, s.data[e + 3] = 255, c.data[e] = R[e], c.data[e + 1] = R[e + 1], c.data[e + 2] = R[e + 2], c.data[e + 3] = 255, l.data[e] = 255, l.data[e + 1] = 255, l.data[e + 2] = 255, l.data[e + 3] = t;
	}
	return i.putImageData(s, 0, 0), a.putImageData(c, 0, 0), o.putImageData(l, 0, 0), {
		colorCanvas: t,
		srgbColorCanvas: n,
		coverageCanvas: r
	};
}
var Ue = Object.freeze([
	Object.freeze([-.9609375, -.7265625]),
	Object.freeze([.9609375, -.7265625]),
	Object.freeze([0, .9140625])
]), We = 1.16465;
function Ge(e) {
	return Math.max(0, Math.min(1, Number(e) || 0));
}
function Ke(e, t, n) {
	let r = Ge((n - e) / (t - e));
	return r * r * (3 - 2 * r);
}
function qe(e, t) {
	let n = Infinity, r = !0;
	for (let i = 0; i < Ue.length; i++) {
		let a = Ue[i], o = Ue[(i + 1) % Ue.length], s = o[0] - a[0], c = o[1] - a[1], l = e - a[0], u = t - a[1], d = s * s + c * c, f = Ge((l * s + u * c) / d), p = l - s * f, m = u - c * f;
		n = Math.min(n, p * p + m * m), r && (r = s * u - c * l >= 0);
	}
	return Math.sqrt(n) * (r ? -1 : 1);
}
function Je(e, t, n) {
	let r = Ge(n);
	if (r >= 1) return Math.hypot(e, t) - 1;
	let i = Math.max(1e-6, 1 - r);
	return qe(e / i, t / i) * i - r;
}
function Ye(e, t, n) {
	let r = Xe(n);
	return [.5 + ((Number(e) || 0) - .5) / r, .5 + ((Number(t) || 0) - .5) / r];
}
function Xe(e) {
	return 1 + We * Ge(e);
}
function Ze(e, t, n, r = 1 / 128) {
	let i = Ge(n), a = Je((Number(e) || 0) * 2 - 1, (Number(t) || 0) * 2 - 1, i), o = Math.max(1e-6, Number(r) || 0) * 2;
	return 1 - Ke(-o, o, a);
}
function Qe(e) {
	let t = Ge(e), n = /* @__PURE__ */ new Uint8Array(16384);
	for (let e = 0; e < 128; e++) for (let r = 0; r < 128; r++) n[e * 128 + r] = Math.round(Ze((r + .5) / 128, (e + .5) / 128, t) * 255);
	return n;
}
var $e = "AAAAAK2urbT/+/////////f39/+kpKS2OTo5GQAAACSqp6qRpKSkkf///9oQDBAOVVVVbaqqqtpVVVVIpaalpKqrqrYABAAAAAAAFwAEACRlY2VxVVdVbRgYGAj/+//b3t/e3lVTVUiqp6q2qqqqtlVTVSRVVVUkqqqqkRAUEBP38/fsAAAAIVpXWm1SUVJlCAQIAKyrrNrCwcLIWldaSEpFSkGko6S29/P3/6SmpLako6SRpKakkefj5+T39/faWllaWgAEACL3+/fxUlZSZ1JTUm3FxcXl9/P32lJRUktSU1JIp6intvf79/+sq6y2CAQIJAgMCCSnqKeRrKuskQgMCAD3+/fa//v/2mNlY2SlpqWnCAgIJFdVV21aWVptCAgIAFdVV0haWVpIvbq9wD8+Pzavq6+aEAwQFU9PT23v7+//UlJSbe/v79pPT09IUlJSSK2ura8hJCElp6enkaSopJFXV1dtUlZSbcbDxshCQUI5r7CvnBAUEBn38/fzVVZVbVVWVUiqqKq2KSwpK+fr5/tNTk0jrKqskZqcmo/////pa2lraaqrqtpVV1VI9/f396SnpJGEgoSCAAAAElpaWkmkp6S2rKystggICAFPT08k7+/v/VJSUiSfn5+Q////63Nxc3MFBQUFV1ZXSKyqrLaMjoyMn5+fkQAAABRfXV9uEAwQAq+ur9rOy87LCAgICEpKSl+6uLrDMSwxLaSipJFSUVJt1tPW00JFQkTn5+fkTU1NYQ==", et = "/wD/AP8A/wD/AP8A/wD/AIsAAQEEAnQDAQQBBQUAAQYEAnQDAQQBBwYAAQgDAnQDAQkIAAEKdQMBCgELCAABDHUDAQwKAAENcwMBDQsAAQ5zAwEODAABDwQCbQMBEAIRCwABEgQCbQMBEwIRDAABFAMCbAMBFQMRDAABFgEXAgJrAwEYBBENAAEZAgJrAwEOEgABGgECagMBGxMAARwBAmoDAR0UAAEIaQMBHhUAAR8BCmcDASABIRYAASJnAwEjFwABJAElZQMBJhgAASQBJ2UDASgYAAIRASkBKmADAgQBKwERGAACEQETASpgAwIEARMBERgAAxEBLGADAQQBLQIRGAAEEQEuXwMBLwMRHAABDl8DATAgAAEbXQMBGyEAAR1dAwEdIgABHlsDAR4hAAIRATEBMlgDAioBEwERIAADEQEzWAMBKgE0AhEgAAQRATVXAwE2AxEgAAQRATdXAwE4AxEkAAEkATkCOlADAwIBOygAASQBPAI6UAMDAgE9KAACJAE+ATpQAwICAT8BQCgAAyQBQVADAQIBQgJAKwABQ1EDAQwuAAENTwMBDS8AAQ5PAwEOMAABG00DAUQwAAEkATwCBEgDAwIBRTAAAiQBRgEESAMCAgFHAUgwAAMkAS9IAwECAUICSDAAAyQBSUgDAQIBSgJINAABGgMCQAMEAgFLNwABHAMCQAMEAgFMOAABCAICQAMDAgFNOQABBwICQAMDAgFOOgABTwFQQAMCBAFRPAABUkADAQQBLz0AAVNAAwEEAVQ+AAFVPwMBBT8AAUUDBDgDBDoBVj8AAUgBVwIEOAMDOgFYQAACSAEvAQQ4AwI6AUEBEUAAAkgBWQEEOAMCOgFaARFDAAFbOQMBDUUAAVw5AwEORgABXTcDAR5HAAFeNgMBXwEHRwABEQFgAgIzAwEiSAACEQFCAQIyAwEKASRIAAIRAWEBAjIDAScBJEgAAxEBYjEDATsCJEsAAWMEAiwDAWQBZU4AAWYDAiwDAWdPAAFIAUICAisDAWhQAAFIAUcCAisDAWlSAAENKwMBagERUgABDisDAWsBEVMAARspAwEQAhFTAAEHAWwoAwETAhFUAAFtAzokAwFuWAABQQI6IwMBCgFvWAABOAI6IwMBcFoAAXEBOiIDAXIBc1oAAXQBdSADAgQBdlwAAXcgAwEEAQldAAEHAXgfAwEEAQdeAAF5HwMBUV8AASQBQQI6GAMDAgFCAXpfAAEkAXsCOhgDAwIBSmAAAiQBOQE6GAMCAgF8AUhgAAIkATwBOhgDAgIBRQFIYwABfRgDAVABfmUAAX8BChcDAVJnAAGAFwMBT2cAAYEBghUDAYNoAAERAWECAhMDASdoAAIRAWIBAhIDATsBJGgAAhEBEwECEgMBPAEkaAADEQFgEQMBIgIkawABhAFCAwIMAwEYbwABGQMCDAMBhXAAARoCAgsDAYZxAAEcAgILAwGHcgABiAEqCgMBPwEkcgABBwE2CQMBCgE8ASRzAAGJCQMBIgIkdAABigcDASUDJHQAATgDOgQCAYt4AAFxAjoDAgF8eQABBwI6AwIBRXoAAW0BOgICAWYBSHsAAYwBKgE2fQABjQEqAYl+AAGI/wD/AMEA", tt = "/wD/AP8A/wD/AP8A/wD/AIsAAa54/wH3AaQFAAEZeP8B9wcAAZF3/wGRCAAB2nX/AdoBDggAAVV1/wFVCgABqnP/AaoLAAFIc/8BSAwAAaRx/wGrDgBx/wEEDgABZW//AVcPAAEIAdtt/wHeEQABSG3/AUgSAAGqa/8BqhMAASRr/wEkFAABkWn/AZEVAAETAdpn/wHsFwABWmf/AVIYAAGsZf8BwhkAAUhl/wFBGgABpAH3YP8C9wGmGwABBAH3YP8C9wEEHAABkWD/AfcBkR4AAeRf/wHaHwABSF//AVogAAGqXf8BqiEAASRd/wEkIgABkVv/AZEjAAEEAfFY/wL3AQQkAAFWWP8B9wFTJgABxVf/AdonAAFLV/8BSCgAAagC+1P/AawpAAEIAvtT/wEMKgABkQH7Uv8BkSwAAdpR/wHaLQABZFH/AVUuAAGqT/8Bqi8AAUhP/wFIMAABqk3/AaYxAAEIAvdL/wEIMgABVwH3Sv8BWjQAAdpJ/wHaNQABSEn/AUg2AAGqR/8BvTcAASRH/wE2OAABkUX/AZo6AEX/ARA6AAFPAe9A/wL3AVI8AAHaQP8B9wHaPQABSED/AfcBSD4AAa4//wGkPwABCAP3OP8E+wEkQAABkQL3OP8D+wGRQgAB2gH3OP8C+wHaQwABVwH3OP8C+wFWRAABxjn/AapFAAE5Of8BSEYAAZw3/wGRRwABFDb/AfNJAAFWNf8BWkoAAdoz/wHaSwABSDP/AUhMAAGqMf8BrE0AASsw/wHrASNOAAGRL/8Bj1AAAdot/wHpUQABWi3/AWlSAAGqK/8Bq1MAAUgr/wFIVAABqin/AatWAAH3KP8BBFYAAZED+yT/AYJYAAHaAvsj/wHaWQABSAL7I/8BSVoAAacB+yL/AawBAVoAASQB7yD/AvcBJFwAAZAg/wH3AZFeAAHrH/8B918AAXMf/wFSYAAB2gL7G/8B2gEFYAABSAL7G/8BSGIAAagB+xr/AaxjAAEIAfsa/wEIZAABjBj/Ae8BkWYAAdoX/wHaZwABXxf/AU9nAAECAa8V/wHLaQABSBX/AUhqAAGqE/8BrGsAAQQT/wEIbAABVhH/AVptAAEIAdoP/wHebwABSA//AUpwAAGqDf8BunEAASQN/wEtcgABkQH3Cv8BkXQAAdoJ/wHaAQh0AAFSCf8BWnYAAdMH/wGsdwABSAP7BP8BRHgAAacC+wP/Aax6AAL7A/8BCHoAAZEB+wL/AZF8AAHkAfcB2n0AAU0B9wFSfgABkf8A/wDBAA==";
function nt(e) {
	let t = globalThis.atob(e), n = new Uint8Array(t.length);
	for (let e = 0; e < t.length; e++) n[e] = t.charCodeAt(e);
	return n;
}
function rt() {
	let e = nt($e), t = nt(et), n = /* @__PURE__ */ new Uint8Array(65536), r = 0;
	for (let i = 0; i < t.length; i += 2) {
		let a = t[i], o = t[i + 1] * 4;
		for (let t = 0; t < a; t++) n[r] = e[o], n[r + 1] = e[o + 1], n[r + 2] = e[o + 2], n[r + 3] = e[o + 3], r += 4;
	}
	if (r !== n.length) throw Error("三角纹理 RLE 长度无效");
	return n;
}
function it() {
	let e = nt(tt), t = /* @__PURE__ */ new Uint8Array(16384), n = 0;
	for (let r = 0; r < e.length; r += 2) {
		let i = e[r], a = e[r + 1];
		t.fill(a, n, n + i), n += i;
	}
	if (n !== t.length) throw Error("三角 Coverage RLE 长度无效");
	return t;
}
function at(e) {
	let t = e / 255, n = t <= .04045 ? t / 12.92 : ((t + .055) / 1.055) ** 2.4;
	return Math.round(n * 255);
}
var z = rt(), ot = it(), st = (() => {
	let e = z.slice();
	for (let t = 0; t < ot.length; t++) e[t * 4 + 3] = ot[t];
	return e;
})();
function ct(e) {
	if (Number.isFinite(e)) return (Math.trunc(e) % 2 + 2) % 2;
	if (!Array.isArray(e) || e.length < 3) return 0;
	let t = e.map((e) => Number(e?.[1])).filter((e) => Number.isFinite(e));
	if (t.length < 3) return 0;
	let n = Math.min(...t), r = Math.max(...t), i = Math.max(1e-6, (r - n) * .001);
	return +(t.filter((e) => Math.abs(e - n) <= i).length < t.filter((e) => Math.abs(e - r) <= i).length);
}
function lt(e) {
	if (typeof e != "function") return null;
	let t = e(), n = e(), r = e(), i = e();
	t.width = 128, t.height = 128, n.width = 128, n.height = 128, r.width = 128, r.height = 128, i.width = 128, i.height = 128;
	let a = t.getContext("2d"), o = n.getContext("2d"), s = r.getContext("2d"), c = i.getContext("2d");
	if (!a || !o || !s || !c || typeof a.createImageData != "function" || typeof o.createImageData != "function" || typeof s.createImageData != "function" || typeof c.createImageData != "function") return t.width = 0, t.height = 0, n.width = 0, n.height = 0, r.width = 0, r.height = 0, i.width = 0, i.height = 0, null;
	let l = a.createImageData(128, 128), u = o.createImageData(128, 128), d = s.createImageData(128, 128), f = c.createImageData(128, 128);
	for (let e = 0; e < z.length; e += 4) l.data[e] = at(z[e]), l.data[e + 1] = at(z[e + 1]), l.data[e + 2] = at(z[e + 2]), l.data[e + 3] = 255, u.data[e] = z[e], u.data[e + 1] = z[e + 1], u.data[e + 2] = z[e + 2], u.data[e + 3] = 255, d.data[e] = 255, d.data[e + 1] = 255, d.data[e + 2] = 255, d.data[e + 3] = z[e + 3], f.data[e] = 255, f.data[e + 1] = 255, f.data[e + 2] = 255, f.data[e + 3] = ot[e / 4];
	return a.putImageData(l, 0, 0), o.putImageData(u, 0, 0), s.putImageData(d, 0, 0), c.putImageData(f, 0, 0), {
		colorCanvas: t,
		srgbColorCanvas: n,
		alphaCanvas: r,
		coverageCanvas: i
	};
}
//#endregion
//#region src/engine-math.js
var B = Math.PI * 2;
function ut(e, t, n) {
	let r = Math.max(e, t, n), i = Math.min(e, t, n), a = r - i, o = (r + i) / 2;
	if (a === 0) return [
		0,
		0,
		o
	];
	let s = o > .5 ? a / (2 - r - i) : a / (r + i), c;
	return c = r === e ? (t - n) / a + (t < n ? 6 : 0) : r === t ? (n - e) / a + 2 : (e - t) / a + 4, [
		c / 6,
		s,
		o
	];
}
function dt(e, t, n) {
	let r = (e, t, n) => (n < 0 && (n += 1), n > 1 && --n, n < 1 / 6 ? e + (t - e) * 6 * n : n < 1 / 2 ? t : n < 2 / 3 ? e + (t - e) * (2 / 3 - n) * 6 : e);
	if (t === 0) return [
		n,
		n,
		n
	];
	let i = n < .5 ? n * (1 + t) : n + t - n * t, a = 2 * n - i;
	return [
		r(a, i, e + 1 / 3),
		r(a, i, e),
		r(a, i, e - 1 / 3)
	];
}
function ft(e, t, n) {
	let r = p((n - e) / (t - e));
	return r * r * (3 - 2 * r);
}
function pt(e, t) {
	return e.x <= t.x + t.width && t.x <= e.x + e.width && e.y <= t.y + t.height && t.y <= e.y + e.height;
}
function mt(e, t) {
	let n = 0;
	for (; n < e.length;) {
		let r = e[n];
		if (!pt(r, t)) {
			n++;
			continue;
		}
		let i = Math.min(r.x, t.x), a = Math.min(r.y, t.y), o = Math.max(r.x + r.width, t.x + t.width), s = Math.max(r.y + r.height, t.y + t.height);
		t.x = i, t.y = a, t.width = o - i, t.height = s - a;
		let c = r.emissionBounds, l = t.emissionBounds, u = Math.min(c.x, l.x), d = Math.min(c.y, l.y), f = Math.max(c.x + c.width, l.x + l.width), p = Math.max(c.y + c.height, l.y + l.height);
		l.x = u, l.y = d, l.width = f - u, l.height = p - d;
		for (let e of r.waves) t.waves.includes(e) || t.waves.push(e);
		for (let e of r.trailBatches) t.trailBatches.includes(e) || t.trailBatches.push(e);
		for (let e of r.shards ?? []) t.shards.includes(e) || t.shards.push(e);
		e.splice(n, 1), n = 0;
	}
	e.push(t);
}
function ht(e) {
	if (e.length === 0) return null;
	let t = Infinity, n = Infinity, r = -Infinity, i = -Infinity;
	for (let a of e) t = Math.min(t, a.x), n = Math.min(n, a.y), r = Math.max(r, a.x + a.width), i = Math.max(i, a.y + a.height);
	return {
		x: t,
		y: n,
		width: r - t,
		height: i - n
	};
}
function gt(e, t) {
	return e + Math.random() * (t - e);
}
function V(e, t) {
	if (!e || e.length === 0) return 0;
	let n = p(t);
	if (n <= e[0][0]) return e[0][1];
	for (let t = 1; t < e.length; t++) {
		let r = e[t - 1], i = e[t];
		if (n <= i[0]) {
			let e = i[0] - r[0], t = e > 0 ? (n - r[0]) / e : 1;
			return h(r[1], i[1], t);
		}
	}
	return e[e.length - 1][1];
}
function H(e, t) {
	if (!e || e.length === 0) return 0;
	let n = p(t);
	if (n <= e[0][0]) return e[0][1];
	for (let t = 1; t < e.length; t++) {
		let r = e[t - 1], i = e[t];
		if (n <= i[0]) {
			let e = i[0] - r[0], t = e > 0 ? (n - r[0]) / e : 1, a = t * t, o = a * t, s = r[3] ?? 0, c = i[2] ?? 0, l = 2 * o - 3 * a + 1, u = o - 2 * a + t, d = -2 * o + 3 * a, f = o - a;
			return l * r[1] + u * s * e + d * i[1] + f * c * e;
		}
	}
	return e[e.length - 1][1];
}
function _t(e, t) {
	if (!e || e.length === 0) return 0;
	let n = p(t);
	if (n <= e[0][0]) return e[0][1];
	for (let t = 1; t < e.length; t++) {
		let r = e[t - 1], i = e[t];
		if (n <= i[0]) {
			let e = i[0] - r[0], t = e > 0 ? (n - r[0]) / e : 1, a = t * t * (3 - 2 * t);
			return h(r[1], i[1], a);
		}
	}
	return e[e.length - 1][1];
}
function vt(e, t, n = [
	0,
	0,
	0
]) {
	if (!e || e.length === 0) return n[0] = 0, n[1] = 0, n[2] = 0, n;
	let r = p(t);
	if (r <= e[0][0]) return n[0] = e[0][1][0], n[1] = e[0][1][1], n[2] = e[0][1][2], n;
	for (let t = 1; t < e.length; t++) {
		let i = e[t - 1], a = e[t];
		if (r <= a[0]) {
			let e = a[0] - i[0], t = e > 0 ? (r - i[0]) / e : 1;
			return n[0] = h(i[1][0], a[1][0], t), n[1] = h(i[1][1], a[1][1], t), n[2] = h(i[1][2], a[1][2], t), n;
		}
	}
	let i = e[e.length - 1][1];
	return n[0] = i[0], n[1] = i[1], n[2] = i[2], n;
}
//#endregion
//#region src/webgpu-hdr-presentation.js
var U = Object.freeze({
	peak: 3,
	brightness: 1,
	colorPreservation: 0,
	whiteCore: .6,
	whiteStart: 1,
	whiteEnd: 5
}), yt = 1080, bt = yt / 2, xt = bt * .3078824, St = 1.0636684, Ct = "webgl2", wt = /* @__PURE__ */ new Set([
	"canvas2d",
	"webgl2",
	"webgpu",
	"auto"
]), Tt = "webgl2", Et = /* @__PURE__ */ new Set([
	"auto",
	"software",
	"webgl2",
	"native"
]), Dt = /* @__PURE__ */ new Set(["dom", "manual"]), Ot = "scene", kt = /* @__PURE__ */ new Set(["scene", "browser-overlay"]), At = 250 / 255, jt = "source-over", Mt = /* @__PURE__ */ new Set([
	"source-over",
	"screen",
	"plus-lighter"
]), Nt = "dom-backdrop", Pt = /* @__PURE__ */ new Set([
	"dom-backdrop",
	"transparent-window",
	"native"
]), Ft = "coverage", It = "none", Lt = 2, Rt = 4, zt = 32, Bt = 0, Vt = 15.99, Ht = 16, Ut = .01, Wt = "#4ca7ff", Gt = "relative-oklch", Kt = /* @__PURE__ */ new Set(["hue-only", "relative-oklch"]), qt = 1, W = Object.freeze({
	referenceHeight: yt,
	rootDurationMs: 1e3,
	hit: {
		enabled: !1,
		lifetimeMs: 80,
		radius: 24,
		colorKeys: [
			[0, [
				255,
				255,
				255
			]],
			[.5, [
				180,
				220,
				255
			]],
			[1, [
				61,
				100,
				255
			]]
		],
		alphaKeys: [
			[0, 1],
			[.4, .8],
			[1, 0]
		]
	},
	flare: {
		enabled: !1,
		lifetimeMs: 150,
		radius: 36,
		rayCount: 6,
		colorKeys: [
			[0, [
				255,
				255,
				255
			]],
			[.3, [
				180,
				220,
				255
			]],
			[1, [
				61,
				100,
				255
			]]
		],
		alphaKeys: [
			[0, .7],
			[.5, .3],
			[1, 0]
		]
	},
	disk: {
		lifetimeMs: 200,
		radius: .12 * bt,
		colorKeys: [[0, [
			255,
			255,
			255
		]], [.1205921, [
			.2971698 * 255,
			166.5880575,
			255
		]]],
		alphaKeys: [
			[0, 1],
			[.1088273, 1],
			[1, 0]
		],
		sizeKeys: [
			[
				0,
				.32583582,
				2.4004734,
				2.4004734
			],
			[
				.21392822,
				.7159773,
				.9115745,
				.9115745
			],
			[
				1,
				1,
				0,
				0
			]
		],
		textureRadialEnergyKeys: [
			[0, 1],
			[.84, 1],
			[.88, 1],
			[.885, .127021063],
			[.89, .029392051],
			[.895, .010453372],
			[.9, .003970262],
			[.905, 231299e-9],
			[.91, 26848e-9],
			[.915, 2303e-9],
			[.92, 0],
			[1, 0]
		]
	},
	rings: {
		count: 2,
		lifetimeMs: 600,
		radiusMin: .12 * bt * St,
		radiusMax: .14 * bt * St,
		bandToOuterRadius: .0598573766034603,
		widthStart: 1,
		widthEnd: 1,
		angularVelocityMultiplier: 11.170107,
		angularVelocityMinKeys: [[.14903903, 1], [1, .45561826]],
		angularVelocityMaxKeys: [[.15865384, .79881656], [1, -.06509134]],
		rotationDirection: -1,
		hdrIntensity: 5.992157,
		colorKeys: [
			[.1117723, [
				255,
				255,
				255
			]],
			[.5000076, [
				.2971698 * 255,
				166.5880575,
				255
			]],
			[1, [
				.2971698 * 255,
				166.5880575,
				255
			]]
		],
		sizeKeys: [
			[
				.007209778,
				.42050898,
				2.4004734,
				2.4004734
			],
			[
				.21392822,
				.7159773,
				.9115745,
				.9115745
			],
			[
				1,
				1,
				0,
				0
			]
		],
		dissolveKeys: [
			[
				0,
				1,
				0,
				0
			],
			[
				.2,
				0,
				0,
				2.4249368
			],
			[
				1,
				1,
				.27735636,
				.27735636
			]
		],
		arcSamples: 64,
		radialSamples: 1,
		textureUvMin: .0005000000237487257,
		textureUvMax: .999500036239624,
		dissolveDirection: 1
	},
	shards: {
		hdrIntensity: 5.992157,
		roundness: 0,
		startColor: [
			.5377358,
			.5377358,
			.5377358
		],
		clickCount: 4,
		clickLifetimeMinMs: 600,
		clickLifetimeMaxMs: 700,
		clickRadius: .3 * xt,
		clickSpeedMin: .3 * xt,
		clickSpeedMax: .4 * xt,
		trailLifetimeMinMs: 200,
		trailLifetimeMaxMs: 400,
		trailRadius: .15 * xt,
		trailSpeedMin: .2 * xt,
		trailSpeedMax: .3 * xt,
		sizeMin: .1 * xt,
		sizeMax: .2 * xt,
		sizeKeys: [
			[
				0,
				0,
				0,
				0
			],
			[
				.15445095,
				1,
				0,
				0
			],
			[
				1,
				0,
				-2.1621501,
				-2.1621501
			]
		],
		textureFrames: [[
			[-.48046875, -.36328125],
			[.48046875, -.36328125],
			[0, .45703125]
		], [
			[0, -.45703125],
			[.48046875, .36328125],
			[-.48046875, .36328125]
		]],
		colorKeys: [
			[0, [
				255,
				255,
				255
			]],
			[.1823606, [
				255,
				255,
				255
			]],
			[.282353, [
				95.0235825,
				.7731873 * 255,
				255
			]],
			[.4617685, [
				95.00000265,
				197.0000205,
				255
			]],
			[.6617685, [
				90.000006,
				186.000009,
				.9450981 * 255
			]],
			[.8264744, [
				95.00000265,
				197.0000205,
				255
			]],
			[1, [
				95.00000265,
				197.0000205,
				255
			]]
		],
		alphaKeys: [
			[0, 1],
			[.2882429, 1],
			[.3647059, 0],
			[.4705882, 1],
			[.5735256, 0],
			[.6676432, 1],
			[.7558862, 0],
			[.8529488, 1],
			[1, 1]
		],
		trailSpacing: bt / 5,
		maxCount: 50
	},
	trail: {
		lifetimeMs: 300,
		geometryWidth: .005 * bt,
		width: .005 * bt,
		minVertexDistance: .01 * bt,
		numCornerVertices: 4,
		numCapVertices: 1,
		outerGlowWidth: 9,
		trailOpacity: 1,
		gradient: [
			[0, [
				0,
				0,
				0
			]],
			[.5794156, [
				0,
				24.191827,
				72
			]],
			[.97941558, [
				0,
				99.598249,
				255
			]],
			[1, [
				0,
				99.598249,
				255
			]]
		],
		coverageLongitudinalKeys: [
			[0, 0],
			[.248532, 0],
			[.97941558, 1],
			[1, 1]
		],
		textureLongitudinalKeys: [
			[0, 0],
			[.248532, 0],
			[.311155, .002428251],
			[.373777, .021219072],
			[.436399, .068478133],
			[.499022, .144128269],
			[.561644, .462077113],
			[.624266, .672443723],
			[.686888, .791298368],
			[.749511, .930109875],
			[.812133, 1],
			[1, 1]
		],
		textureTransverseProfileKeys: [
			[0, [
				0,
				0,
				0,
				0,
				0,
				0,
				0,
				0,
				0
			]],
			[.248532, [
				0,
				0,
				0,
				0,
				0,
				0,
				0,
				0,
				0
			]],
			[.311155, [
				1,
				1,
				.625,
				0,
				0,
				0,
				0,
				0,
				0
			]],
			[.373777, [
				1,
				1,
				.7167,
				.3534,
				.1144,
				0,
				0,
				0,
				0
			]],
			[.436399, [
				1,
				1,
				.7956,
				.5387,
				.283,
				.0757,
				0,
				0,
				0
			]],
			[.499022, [
				1,
				.9605,
				.8657,
				.6613,
				.4191,
				.1786,
				.0279,
				0,
				0
			]],
			[.561644, [
				1,
				1,
				.9277,
				.4599,
				.2906,
				.1564,
				.0591,
				.0013,
				.0026
			]],
			[.624266, [
				1,
				.9687,
				.9534,
				.8881,
				.6621,
				.2342,
				.1006,
				.0149,
				.0018
			]],
			[.686888, [
				1,
				.9804,
				.9515,
				.8952,
				.8188,
				.5912,
				.1858,
				.0382,
				.0019
			]],
			[.749511, [
				1,
				1,
				.9457,
				.9018,
				.8341,
				.723,
				.4968,
				.0699,
				.0016
			]],
			[.812133, [
				1,
				1,
				.9734,
				.9647,
				.9047,
				.7991,
				.6724,
				.1896,
				.0015
			]],
			[.874755, [
				1,
				1,
				1,
				1,
				.9734,
				.9301,
				.7991,
				.4022,
				.0015
			]],
			[.937378, [
				1,
				1,
				1,
				1,
				1,
				1,
				.9301,
				.5,
				.0015
			]],
			[1, [
				1,
				1,
				1,
				1,
				1,
				1,
				.9867,
				.591,
				.0015
			]]
		]
	},
	bloom: {
		threshold: 1,
		softKnee: 0,
		clamp: 65472,
		intensity: 1.7,
		diffusion: 7,
		resolutionScale: .5,
		emissionRange: 23.968628,
		diskEmission: 2,
		trailEmission: 23.968628,
		trailCoverageScale: 1,
		trailEmissionAlpha: 1,
		clickEmissionScale: 1,
		ringEmissionAlpha: 1,
		diskEmissionAlpha: 1,
		ringBlur: 80,
		ringAlpha: .35,
		diskBlur: 65,
		diskAlpha: .65,
		trailAlpha: .18
	}
}), Jt = 2, Yt = Object.freeze({
	hit: 10,
	flare: 20,
	disk: 30,
	rings: 40,
	shards: 50,
	trail: 60,
	bloom: 70
}), Xt = Object.freeze({
	"hit.enabled": 10,
	"hit.lifetimeMs": 20,
	"hit.radius": 30,
	"flare.enabled": 40,
	"flare.lifetimeMs": 50,
	"flare.radius": 60,
	"flare.rayCount": 70,
	"disk.lifetimeMs": 80,
	"disk.radius": 90,
	"rings.count": 100,
	"rings.lifetimeMs": 110,
	"rings.radiusMin": 120,
	"rings.radiusMax": 130,
	"rings.bandToOuterRadius": 140,
	"rings.widthStart": 150,
	"rings.widthEnd": 160,
	"rings.angularVelocityMultiplier": 170,
	"rings.rotationDirection": 180,
	"rings.hdrIntensity": 190,
	"rings.arcSamples": 200,
	"rings.radialSamples": 210,
	"rings.dissolveDirection": 220,
	"shards.hdrIntensity": 230,
	"shards.clickCount": 240,
	"shards.clickLifetimeMinMs": 250,
	"shards.clickLifetimeMaxMs": 260,
	"shards.clickRadius": 270,
	"shards.clickSpeedMin": 280,
	"shards.clickSpeedMax": 290,
	"shards.roundness": 295,
	"shards.trailLifetimeMinMs": 300,
	"shards.trailLifetimeMaxMs": 310,
	"shards.trailRadius": 320,
	"shards.trailSpeedMin": 330,
	"shards.trailSpeedMax": 340,
	"shards.sizeMin": 350,
	"shards.sizeMax": 360,
	"shards.trailSpacing": 370,
	"shards.maxCount": 380,
	"trail.lifetimeMs": 390,
	"trail.geometryWidth": 400,
	"trail.width": 410,
	"trail.minVertexDistance": 420,
	"trail.numCornerVertices": 430,
	"trail.numCapVertices": 440,
	"trail.outerGlowWidth": 450,
	"trail.trailOpacity": 460,
	"bloom.threshold": 470,
	"bloom.softKnee": 480,
	"bloom.clamp": 490,
	"bloom.intensity": 500,
	"bloom.diffusion": 510,
	"bloom.resolutionScale": 520,
	"bloom.emissionRange": 530,
	"bloom.diskEmission": 540,
	"bloom.trailEmission": 550,
	"bloom.trailCoverageScale": 560,
	"bloom.trailEmissionAlpha": 570,
	"bloom.clickEmissionScale": 580,
	"bloom.ringEmissionAlpha": 590,
	"bloom.diskEmissionAlpha": 600,
	"bloom.ringBlur": 610,
	"bloom.ringAlpha": 620,
	"bloom.diskBlur": 630,
	"bloom.diskAlpha": 640,
	"bloom.trailAlpha": 650
}), Zt = Object.freeze({
	"hit.lifetimeMs": [
		20,
		200,
		1
	],
	"hit.radius": [
		10,
		60,
		.01
	],
	"flare.lifetimeMs": [
		50,
		300,
		1
	],
	"flare.radius": [
		10,
		80,
		.01
	],
	"flare.rayCount": [
		3,
		12,
		1
	],
	"disk.lifetimeMs": [
		50,
		500,
		1
	],
	"disk.radius": [
		20,
		120,
		.01
	],
	"rings.count": [
		0,
		6,
		1
	],
	"rings.lifetimeMs": [
		50,
		2e3,
		1
	],
	"rings.radiusMin": [
		20,
		120,
		.01
	],
	"rings.radiusMax": [
		20,
		120,
		.01
	],
	"rings.bandToOuterRadius": [
		.01,
		.2,
		1e-4
	],
	"rings.widthStart": [
		.25,
		2,
		.01
	],
	"rings.widthEnd": [
		.25,
		2,
		.01
	],
	"rings.angularVelocityMultiplier": [
		1,
		30,
		.01
	],
	"rings.rotationDirection": [
		-1,
		1,
		2
	],
	"rings.hdrIntensity": [
		0,
		8,
		.01
	],
	"rings.arcSamples": [
		24,
		192,
		1
	],
	"rings.radialSamples": [
		1,
		16,
		1
	],
	"rings.dissolveDirection": [
		-1,
		1,
		2
	],
	"shards.hdrIntensity": [
		0,
		8,
		.01
	],
	"shards.clickCount": [
		0,
		12,
		1
	],
	"shards.clickLifetimeMinMs": [
		100,
		1e3,
		1
	],
	"shards.clickLifetimeMaxMs": [
		100,
		1e3,
		1
	],
	"shards.clickRadius": [
		0,
		200,
		.01
	],
	"shards.clickSpeedMin": [
		0,
		200,
		.01
	],
	"shards.clickSpeedMax": [
		0,
		200,
		.01
	],
	"shards.roundness": [
		0,
		1,
		.01
	],
	"shards.trailLifetimeMinMs": [
		50,
		500,
		1
	],
	"shards.trailLifetimeMaxMs": [
		50,
		500,
		1
	],
	"shards.trailRadius": [
		0,
		100,
		.01
	],
	"shards.trailSpeedMin": [
		0,
		150,
		.01
	],
	"shards.trailSpeedMax": [
		0,
		150,
		.01
	],
	"shards.sizeMin": [
		0,
		100,
		.01
	],
	"shards.sizeMax": [
		0,
		100,
		.01
	],
	"shards.trailSpacing": [
		10,
		500,
		.01
	],
	"shards.maxCount": [
		0,
		500,
		1
	],
	"trail.lifetimeMs": [
		50,
		2e3,
		1
	],
	"trail.geometryWidth": [
		1,
		8,
		.01
	],
	"trail.width": [
		1,
		25,
		.01
	],
	"trail.minVertexDistance": [
		1,
		20,
		.01
	],
	"trail.numCornerVertices": [
		0,
		12,
		1
	],
	"trail.numCapVertices": [
		0,
		6,
		1
	],
	"trail.outerGlowWidth": [
		1,
		40,
		.1
	],
	"trail.trailOpacity": [
		0,
		1,
		.01
	],
	"bloom.threshold": [
		0,
		5,
		.01
	],
	"bloom.softKnee": [
		0,
		1,
		.01
	],
	"bloom.clamp": [
		1,
		65504,
		1
	],
	"bloom.intensity": [
		0,
		2,
		.01
	],
	"bloom.diffusion": [
		0,
		10,
		.01
	],
	"bloom.resolutionScale": [
		.1,
		.75,
		.01
	],
	"bloom.emissionRange": [
		1,
		64,
		.01
	],
	"bloom.diskEmission": [
		0,
		8,
		.01
	],
	"bloom.trailEmission": [
		0,
		64,
		.01
	],
	"bloom.trailCoverageScale": [
		0,
		4,
		.01
	],
	"bloom.trailEmissionAlpha": [
		0,
		1,
		.01
	],
	"bloom.clickEmissionScale": [
		0,
		4,
		.01
	],
	"bloom.ringEmissionAlpha": [
		0,
		1,
		.01
	],
	"bloom.diskEmissionAlpha": [
		0,
		1,
		.01
	],
	"bloom.ringBlur": [
		0,
		200,
		.1
	],
	"bloom.ringAlpha": [
		0,
		1,
		.01
	],
	"bloom.diskBlur": [
		0,
		200,
		.1
	],
	"bloom.diskAlpha": [
		0,
		1,
		.01
	],
	"bloom.trailAlpha": [
		0,
		1,
		.01
	]
}), Qt = Object.freeze({
	"rings.radiusMin": ["rings.radiusMax"],
	"rings.radiusMax": ["rings.radiusMin"],
	"rings.widthStart": ["rings.widthEnd"],
	"rings.widthEnd": ["rings.widthStart"],
	"shards.clickLifetimeMinMs": ["shards.clickLifetimeMaxMs"],
	"shards.clickLifetimeMaxMs": ["shards.clickLifetimeMinMs"],
	"shards.clickSpeedMin": ["shards.clickSpeedMax"],
	"shards.clickSpeedMax": ["shards.clickSpeedMin"],
	"shards.trailLifetimeMinMs": ["shards.trailLifetimeMaxMs"],
	"shards.trailLifetimeMaxMs": ["shards.trailLifetimeMinMs"],
	"shards.trailSpeedMin": ["shards.trailSpeedMax"],
	"shards.trailSpeedMax": ["shards.trailSpeedMin"],
	"shards.sizeMin": ["shards.sizeMax"],
	"shards.sizeMax": ["shards.sizeMin"]
});
function $t(e) {
	if (typeof e != "object" || !e || Object.isFrozen(e)) return e;
	for (let t of Object.values(e)) $t(t);
	return Object.freeze(e);
}
function G(e, t, n = {}) {
	let r = e.split("."), i = W;
	for (let e of r) i = i[e];
	return {
		path: e,
		type: t,
		default: i,
		...n
	};
}
function en(e) {
	let t = e.path.split(".")[0], n = Zt[e.path], r = {
		...e,
		order: Xt[e.path],
		group: t,
		groupOrder: Yt[t],
		labelKey: `baClickFx.params.${e.path}`,
		groupLabelKey: `baClickFx.paramGroups.${t}`,
		linkedParams: Qt[e.path] ?? []
	};
	return n && (r.display = {
		min: n[0],
		max: n[1],
		step: n[2]
	}), r;
}
var tn = $t([
	G("hit.enabled", "boolean", { unit: "boolean" }),
	G("hit.lifetimeMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("hit.radius", "number", {
		min: 1,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("flare.enabled", "boolean", { unit: "boolean" }),
	G("flare.lifetimeMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("flare.radius", "number", {
		min: 1,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("flare.rayCount", "number", {
		min: 1,
		max: 64,
		step: 1,
		unit: "count"
	}),
	G("disk.lifetimeMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("disk.radius", "number", {
		min: 1,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("rings.count", "number", {
		min: 0,
		max: 64,
		step: 1,
		unit: "count"
	}),
	G("rings.lifetimeMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("rings.radiusMin", "number", {
		min: 0,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("rings.radiusMax", "number", {
		min: 0,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("rings.bandToOuterRadius", "number", {
		min: 0,
		max: 1,
		step: 1e-4,
		unit: "ratio"
	}),
	G("rings.widthStart", "number", {
		min: 0,
		max: 8,
		step: .01,
		unit: "multiplier"
	}),
	G("rings.widthEnd", "number", {
		min: 0,
		max: 8,
		step: .01,
		unit: "multiplier"
	}),
	G("rings.angularVelocityMultiplier", "number", {
		min: 0,
		max: 100,
		step: .01,
		unit: "multiplier"
	}),
	G("rings.rotationDirection", "number", {
		min: -1,
		max: 1,
		step: 2,
		unit: "direction"
	}),
	G("rings.hdrIntensity", "number", {
		min: 0,
		max: 64,
		step: .01,
		unit: "linear-hdr"
	}),
	G("rings.arcSamples", "number", {
		min: 3,
		max: 1024,
		step: 1,
		unit: "samples"
	}),
	G("rings.radialSamples", "number", {
		min: 1,
		max: 32,
		step: 1,
		unit: "samples"
	}),
	G("rings.dissolveDirection", "number", {
		min: -1,
		max: 1,
		step: 2,
		unit: "direction"
	}),
	G("shards.hdrIntensity", "number", {
		min: 0,
		max: 64,
		step: .01,
		unit: "linear-hdr"
	}),
	G("shards.clickCount", "number", {
		min: 0,
		max: 1e3,
		step: 1,
		unit: "count"
	}),
	G("shards.clickLifetimeMinMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("shards.clickLifetimeMaxMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("shards.clickRadius", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px"
	}),
	G("shards.clickSpeedMin", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px-per-second"
	}),
	G("shards.clickSpeedMax", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px-per-second"
	}),
	G("shards.roundness", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("shards.trailLifetimeMinMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("shards.trailLifetimeMaxMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("shards.trailRadius", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px"
	}),
	G("shards.trailSpeedMin", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px-per-second"
	}),
	G("shards.trailSpeedMax", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px-per-second"
	}),
	G("shards.sizeMin", "number", {
		min: 0,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("shards.sizeMax", "number", {
		min: 0,
		max: 2e3,
		step: .01,
		unit: "px"
	}),
	G("shards.trailSpacing", "number", {
		min: 1,
		max: 5e3,
		step: .01,
		unit: "px"
	}),
	G("shards.maxCount", "number", {
		min: 0,
		max: 1e4,
		step: 1,
		unit: "count"
	}),
	G("trail.lifetimeMs", "number", {
		min: 1,
		max: 1e4,
		step: 1,
		unit: "ms"
	}),
	G("trail.geometryWidth", "number", {
		min: 0,
		max: 1e3,
		step: .01,
		unit: "px"
	}),
	G("trail.width", "number", {
		min: 0,
		max: 1e3,
		step: .01,
		unit: "px"
	}),
	G("trail.minVertexDistance", "number", {
		min: 0,
		max: 5e3,
		step: .01,
		unit: "px"
	}),
	G("trail.numCornerVertices", "number", {
		min: 0,
		max: 64,
		step: 1,
		unit: "count"
	}),
	G("trail.numCapVertices", "number", {
		min: 0,
		max: 64,
		step: 1,
		unit: "count"
	}),
	G("trail.outerGlowWidth", "number", {
		min: 0,
		max: 1e3,
		step: .1,
		unit: "px"
	}),
	G("trail.trailOpacity", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.threshold", "number", {
		min: 0,
		max: 64,
		step: .01,
		unit: "gamma-hdr"
	}),
	G("bloom.softKnee", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.clamp", "number", {
		min: 0,
		max: 65504,
		step: 1,
		unit: "gamma-hdr"
	}),
	G("bloom.intensity", "number", {
		min: 0,
		max: 10,
		step: .01,
		unit: "scalar"
	}),
	G("bloom.diffusion", "number", {
		min: 0,
		max: 10,
		step: .01,
		unit: "scalar"
	}),
	G("bloom.resolutionScale", "number", {
		min: .1,
		max: .75,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.emissionRange", "number", {
		min: 1,
		max: 65504,
		step: .01,
		unit: "linear-hdr"
	}),
	G("bloom.diskEmission", "number", {
		min: 0,
		max: 64,
		step: .01,
		unit: "linear-hdr"
	}),
	G("bloom.trailEmission", "number", {
		min: 0,
		max: 65504,
		step: .01,
		unit: "linear-hdr"
	}),
	G("bloom.trailCoverageScale", "number", {
		min: 0,
		max: 8,
		step: .01,
		unit: "multiplier"
	}),
	G("bloom.trailEmissionAlpha", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.clickEmissionScale", "number", {
		min: 0,
		max: 4,
		step: .01,
		unit: "multiplier"
	}),
	G("bloom.ringEmissionAlpha", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.diskEmissionAlpha", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.ringBlur", "number", {
		min: 0,
		max: 1e3,
		step: .1,
		unit: "px"
	}),
	G("bloom.ringAlpha", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.diskBlur", "number", {
		min: 0,
		max: 1e3,
		step: .1,
		unit: "px"
	}),
	G("bloom.diskAlpha", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	}),
	G("bloom.trailAlpha", "number", {
		min: 0,
		max: 1,
		step: .01,
		unit: "ratio"
	})
].map(en)), nn = $t([{
	fromVersion: 0,
	toVersion: 1,
	changes: [{
		kind: "replace",
		from: "bloom.scatter",
		to: "bloom.diffusion",
		source: {
			type: "number",
			min: 0
		},
		value: W.bloom.diffusion
	}]
}, {
	fromVersion: 1,
	toVersion: 2,
	changes: []
}]), rn = Object.freeze({
	scale: 1,
	opacity: 1,
	themeColor: Wt,
	themeColorMode: Gt,
	clickEnabled: !0,
	trailEnabled: !0,
	trailAlways: !1,
	inputSource: "dom",
	inputSamplingRate: 0,
	clickTimeScale: 1,
	trailTimeScale: 1,
	outputCompositing: Ot,
	overlayAlphaPolicy: Ft,
	overlayColorCompensation: It,
	overlayAlphaLimit: At,
	hostCompositing: jt,
	hostCompositingSurface: Nt,
	effectBackend: Ct,
	webgpuPreferHdr: !0,
	webgpuHdrPeak: U.peak,
	webgpuHdrBrightness: U.brightness,
	webgpuHdrColorPreservation: U.colorPreservation,
	webgpuHdrWhiteCore: U.whiteCore,
	webgpuHdrWhiteStart: U.whiteStart,
	webgpuHdrWhiteEnd: U.whiteEnd,
	bloomBackend: Tt,
	isolatedCompositing: !1,
	lightBackgroundContrastAlpha: 0,
	maxDpr: 1,
	touchAction: "auto"
});
function an(e) {
	return wt.has(e);
}
function on(e, t = Ct) {
	return an(e) ? e : t;
}
function sn(e) {
	return Et.has(e);
}
function cn(e, t = Tt) {
	return sn(e) ? e : t;
}
function ln(e) {
	return Dt.has(e);
}
function un(e) {
	return e === 0 || Number.isFinite(e) && e >= 1 && e <= 1e3;
}
function dn(e) {
	return kt.has(e);
}
function fn(e, t = Ft) {
	return te(e, t);
}
function pn(e, t = It) {
	return re(e, t);
}
function mn(e) {
	return Number.isFinite(e) && e >= 0 && e <= 1;
}
function hn(e, t = At) {
	let n = Number.isFinite(t) ? Math.max(0, Math.min(1, t)) : At;
	return Number.isFinite(e) ? Math.max(0, Math.min(1, e)) : n;
}
function gn(e) {
	return Mt.has(e);
}
function K(e) {
	return e === "screen" || e === "plus-lighter";
}
function _n(e, t = jt) {
	return gn(e) ? e : t;
}
function vn(e) {
	return Pt.has(e);
}
function yn(e, t = Nt) {
	return vn(e) ? e : t;
}
function bn({ outputCompositing: e = Ot, requestedHostCompositing: t = jt, hostCompositingSurface: n = Nt, hasCompositingReference: r = !1 } = {}) {
	let i = _n(t), a = yn(n), o = K(i);
	return e !== "browser-overlay" || r || !o ? {
		resolvedHostCompositing: "source-over",
		compositingWarning: null
	} : a === "transparent-window" ? {
		resolvedHostCompositing: "source-over",
		compositingWarning: `${i}-requires-visible-backdrop`
	} : {
		resolvedHostCompositing: i,
		compositingWarning: null
	};
}
function xn(e) {
	return Number.isFinite(e) && e >= .01;
}
function Sn(e, t = Wt) {
	return typeof e != "string" || !/^#[0-9a-f]{6}$/i.test(e) ? t : e.toLowerCase();
}
function Cn(e) {
	return Kt.has(e);
}
function wn(e, t = Gt) {
	return Cn(e) ? e : t;
}
function Tn(e, t, n, r) {
	let i = Number.isFinite(t) ? Math.max(n, Math.min(r, t)) : n;
	return Number.isFinite(e) ? Math.max(n, Math.min(r, e)) : i;
}
function En(e, t) {
	let n = 2 ** -52 * Math.max(1, Math.abs(e), Math.abs(t)) * 4;
	return t - e + n >= Ut;
}
function Dn(e = {}, t = U) {
	let n = Tn(e.webgpuHdrPeak, t.webgpuHdrPeak ?? t.peak, Lt, Rt), r = Tn(e.webgpuHdrWhiteCore, t.webgpuHdrWhiteCore ?? t.whiteCore, 0, 1), i = Tn(e.webgpuHdrBrightness, t.webgpuHdrBrightness ?? t.brightness, 0, zt), a = Tn(e.webgpuHdrColorPreservation, t.webgpuHdrColorPreservation ?? t.colorPreservation, 0, 1), o = Tn(e.webgpuHdrWhiteStart, t.webgpuHdrWhiteStart ?? t.whiteStart, Bt, Vt), s = Tn(e.webgpuHdrWhiteEnd, t.webgpuHdrWhiteEnd ?? t.whiteEnd, .01, Ht);
	return {
		webgpuHdrPeak: n,
		webgpuHdrBrightness: i,
		webgpuHdrColorPreservation: a,
		webgpuHdrWhiteCore: r,
		webgpuHdrWhiteStart: o,
		webgpuHdrWhiteEnd: En(o, s) ? s : o + Ut
	};
}
var On = Object.freeze({
	scale: (e) => Number.isFinite(e) && e >= .01,
	opacity: (e) => Number.isFinite(e) && e >= 0 && e <= 1,
	themeColor: (e) => typeof e == "string" && /^#[0-9a-f]{6}$/i.test(e),
	themeColorMode: Cn,
	clickEnabled: (e) => typeof e == "boolean",
	trailEnabled: (e) => typeof e == "boolean",
	trailAlways: (e) => typeof e == "boolean",
	inputSource: ln,
	inputSamplingRate: un,
	clickTimeScale: xn,
	trailTimeScale: xn,
	outputCompositing: dn,
	overlayAlphaPolicy: F,
	overlayColorCompensation: ne,
	overlayAlphaLimit: mn,
	hostCompositing: gn,
	hostCompositingSurface: vn,
	effectBackend: an,
	webgpuPreferHdr: (e) => typeof e == "boolean",
	webgpuHdrPeak: (e) => Number.isFinite(e) && e >= Lt && e <= Rt,
	webgpuHdrBrightness: (e) => Number.isFinite(e) && e >= 0 && e <= zt,
	webgpuHdrColorPreservation: (e) => Number.isFinite(e) && e >= 0 && e <= 1,
	webgpuHdrWhiteCore: (e) => Number.isFinite(e) && e >= 0 && e <= 1,
	webgpuHdrWhiteStart: (e) => Number.isFinite(e) && e >= Bt && e <= Vt,
	webgpuHdrWhiteEnd: (e) => Number.isFinite(e) && e >= Ut && e <= Ht,
	bloomBackend: sn,
	isolatedCompositing: (e) => typeof e == "boolean",
	lightBackgroundContrastAlpha: (e) => Number.isFinite(e) && e >= 0 && e <= 1,
	maxDpr: (e) => Number.isFinite(e) && e >= 1,
	touchAction: (e) => typeof e == "string" && e.trim() !== ""
});
function kn(e, { allowInstanceOptions: t = !1, fallback: n = rn } = {}) {
	if (typeof e != "object" || !e || Array.isArray(e)) throw TypeError("BAClickFX 配置必须是对象");
	for (let [n, r] of Object.entries(e)) {
		if (t && (n === "target" || n === "inputFilter")) {
			if (n === "inputFilter" && r !== void 0 && typeof r != "function") throw TypeError("BAClickFX 配置项 inputFilter 无效");
			continue;
		}
		let e = On[n];
		if (!e) throw TypeError(`BAClickFX 未知配置项: ${n}`);
		if (r !== void 0 && !e(r)) throw TypeError(`BAClickFX 配置项 ${n} 无效`);
	}
	let r = e.webgpuHdrWhiteStart ?? n.webgpuHdrWhiteStart ?? n.whiteStart, i = e.webgpuHdrWhiteEnd ?? n.webgpuHdrWhiteEnd ?? n.whiteEnd;
	if (Number.isFinite(r) && Number.isFinite(i) && !En(r, i)) throw TypeError("BAClickFX 配置项 webgpuHdrWhiteEnd 必须至少比 webgpuHdrWhiteStart 大 0.01");
}
function An(e = {}) {
	kn(e);
	let t = Object.fromEntries(Object.entries(e).filter(([, e]) => e !== void 0)), n = Dn(t, rn);
	return {
		...rn,
		...t,
		themeColor: t.themeColor === void 0 ? rn.themeColor : t.themeColor.toLowerCase(),
		...n
	};
}
//#endregion
//#region src/theme-color.js
var jn = 1e-5, Mn = 1e-7, Nn = 28, Pn = Math.PI * 2;
function Fn(e) {
	return Math.max(0, Math.min(1, e));
}
function In(e) {
	return e <= .04045 ? e / 12.92 : ((e + .055) / 1.055) ** 2.4;
}
function Ln(e) {
	return e <= .0031308 ? e * 12.92 : 1.055 * e ** (1 / 2.4) - .055;
}
function Rn(e) {
	if (typeof e != "string" || !/^#[0-9a-f]{6}$/i.test(e)) throw TypeError("themeColor 必须是 #rrggbb 格式的 sRGB 颜色");
	return [
		Number.parseInt(e.slice(1, 3), 16),
		Number.parseInt(e.slice(3, 5), 16),
		Number.parseInt(e.slice(5, 7), 16)
	];
}
function zn(e) {
	if (!Array.isArray(e) || e.length !== 3) throw TypeError("rgb 必须是包含三个通道的数组");
	for (let t = 0; t < 3; t++) if (!Number.isFinite(e[t]) || e[t] < 0 || e[t] > 255) throw RangeError("rgb 通道必须是 0 到 255 之间的有限数值");
}
function Bn(e) {
	let [t, n, r] = e, i = Math.cbrt(.4122214708 * t + .5363325363 * n + .0514459929 * r), a = Math.cbrt(.2119034982 * t + .6806995451 * n + .1073969566 * r), o = Math.cbrt(.0883024619 * t + .2817188376 * n + .6299787005 * r);
	return [
		.2104542553 * i + .793617785 * a - .0040720468 * o,
		1.9779984951 * i - 2.428592205 * a + .4505937099 * o,
		.0259040371 * i + .7827717662 * a - .808675766 * o
	];
}
function Vn(e) {
	let [t, n, r] = e, i = (t + .3963377774 * n + .2158037573 * r) ** 3, a = (t - .1055613458 * n - .0638541728 * r) ** 3, o = (t - .0894841775 * n - 1.291485548 * r) ** 3;
	return [
		4.0767416621 * i - 3.3077115913 * a + .2309699292 * o,
		-1.2684380046 * i + 2.6097574011 * a - .3413193965 * o,
		-.0041960863 * i - .7034186147 * a + 1.707614701 * o
	];
}
function Hn(e) {
	let [t, n, r] = Bn(e.map((e) => In(e / 255))), i = Math.hypot(n, r);
	return [
		t,
		i,
		i <= jn ? 0 : Math.atan2(r, n)
	];
}
function Un(e) {
	return e - Math.floor(e / Pn) * Pn;
}
function Wn(e, t, n) {
	return Vn([
		e,
		t * Math.cos(n),
		t * Math.sin(n)
	]);
}
function Gn(e) {
	return e.every((e) => Number.isFinite(e) && e >= -1e-7 && e <= 1.0000001);
}
function Kn(e, t, n) {
	let r = Math.max(0, t), i = Wn(e, r, n);
	if (!Gn(i)) {
		let t = 0, a = r;
		for (let r = 0; r < Nn; r++) {
			let r = (t + a) / 2;
			Gn(Wn(e, r, n)) ? t = r : a = r;
		}
		r = t, i = Wn(e, r, n);
	}
	return i.map((e) => Fn(Ln(Fn(e))) * 255);
}
var qn = Hn(Rn(Wt));
function Jn(e = Wt) {
	let t = Rn(e), n = e.toLowerCase(), [r, i, a] = Hn(t), o = i <= jn;
	return Object.freeze({
		color: n,
		identity: n === Wt,
		invisible: r <= Mn,
		coverageScale: Math.max(...t) / 255,
		targetLightness: r,
		chromaScale: o ? 0 : i / qn[1],
		hueShift: o ? 0 : Un(a - qn[2])
	});
}
function Yn(e, t) {
	return t <= qn[0] || e <= qn[0] ? e * t / qn[0] : t + (e - qn[0]) * (1 - t) / (1 - qn[0]);
}
function Xn(e, t) {
	if (zn(e), !t || typeof t != "object") throw TypeError("theme 必须由 createRelativeOklchTheme 创建");
	if (t.identity) return e;
	if (t.invisible) return [
		0,
		0,
		0
	];
	let [n, r, i] = Hn(e);
	return n <= Mn ? [
		0,
		0,
		0
	] : Kn(Yn(n, t.targetLightness), r <= jn ? 0 : r * t.chromaScale, Un(i + t.hueShift));
}
//#endregion
//#region src/bloom-math.js
var Zn = 4;
function Qn(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
function $n(e) {
	return Qn(e, 0, 1);
}
function er(e, t, n) {
	let r = e?.canvas;
	if (!r || !t || typeof e.getImageData != "function" || typeof e.putImageData != "function") return !1;
	let i = Qn(Math.floor(t.minimumX), 0, r.width), a = Qn(Math.floor(t.minimumY), 0, r.height), o = Qn(Math.ceil(t.maximumX + 1), i, r.width), s = Qn(Math.ceil(t.maximumY + 1), a, r.height), c = o - i, l = s - a;
	if (c <= 0 || l <= 0) return !1;
	try {
		let t = e.getImageData(i, a, c, l), r = Math.round($n(n ?? 1) * 255);
		if (r === 255 && t.data instanceof Uint8ClampedArray) return !0;
		let o = !1;
		for (let e = 3; e < t.data.length; e += Zn) t.data[e] > r && (t.data[e] = r, o = !0);
		return o && e.putImageData(t, i, a), !0;
	} catch {
		return !1;
	}
}
function tr(e, t, n) {
	let r = Math.max(0, t), i = r * $n(n) + 1e-5, a = e - r + i;
	return a = Qn(a, 0, i * 2), a = a * a / (i * 4), Math.max(e - r, a, 0);
}
//#endregion
//#region src/engine-materials.js
var nr = [
	76,
	167,
	255
], rr = ut(nr[0] / 255, nr[1] / 255, nr[2] / 255)[0];
function ir(e) {
	if (!/^#[0-9a-f]{6}$/i.test(e)) return 0;
	let [t, n] = ut(parseInt(e.slice(1, 3), 16) / 255, parseInt(e.slice(3, 5), 16) / 255, parseInt(e.slice(5, 7), 16) / 255);
	return n < .02 ? 0 : t - rr;
}
function ar(t) {
	if (e === 0) return t;
	let [n, r, i] = ut(t[0] / 255, t[1] / 255, t[2] / 255);
	if (r < .02) return t;
	let a = n + e;
	a -= Math.floor(a);
	let [o, s, c] = dt(a, r, i);
	return [
		Math.round(o * 255),
		Math.round(s * 255),
		Math.round(c * 255)
	];
}
function or(e) {
	return t ? Xn(e, t) : ar(e);
}
function sr(e, t = 1) {
	let n = or(e);
	return `rgba(${Math.round(f(n[0], 0, 255))}, ${Math.round(f(n[1], 0, 255))}, ${Math.round(f(n[2], 0, 255))}, ${p(t)})`;
}
function q(e) {
	let t = p(e / 255);
	return t <= .04045 ? t / 12.92 : ((t + .055) / 1.055) ** 2.4;
}
function cr(e, n = 1, r = !1, i = [
	0,
	0,
	0
]) {
	let a = Math.max(0, n);
	if (t && !t.identity) {
		let n = Xn(r ? e : e.map((e) => A(p(e / 255)) * 255), t);
		for (let e = 0; e < 3; e++) i[e] = q(n[e]) * a;
		return i;
	}
	let o = t?.identity ? e : ar(e);
	for (let e = 0; e < 3; e++) {
		let t = o[e], n = r ? q(t) : p(t / 255);
		i[e] = n * a;
	}
	return i;
}
function J(e, t, r, i = null) {
	let a = n?.get(e);
	a || (a = e.map(([e, t]) => [e, or(t).map(q)]), n?.set(e, a));
	let o = Math.max(0, r), s = i ? i.map((e) => q(e * 255)) : [
		1,
		1,
		1
	];
	return vt(a, t).map((e, t) => e * s[t] * o);
}
function lr(e, t = 1) {
	let n = p(t), r = p(e[0] * n), i = p(e[1] * n), a = p(e[2] * n), o = Math.max(r, i, a);
	return o <= 1e-5 ? "rgba(0, 0, 0, 0)" : `rgba(${Math.round(r / o * 255)}, ${Math.round(i / o * 255)}, ${Math.round(a / o * 255)}, ${o})`;
}
function ur(e, t = 1, n = t) {
	let r = Math.max(0, t), i = A(Math.max(0, e[0]) * r), a = A(Math.max(0, e[1]) * r), o = A(Math.max(0, e[2]) * r), s = p(Math.max(i, a, o, p(n)));
	return s <= 1e-5 ? [
		0,
		0,
		0,
		0
	] : [
		i / s,
		a / s,
		o / s,
		s
	];
}
function dr(e, t = 1, n = t) {
	let [r, i, a, o] = ur(e, t, n);
	return o <= 1e-5 ? "rgba(0, 0, 0, 0)" : `rgba(${Math.round(r * 255)}, ${Math.round(i * 255)}, ${Math.round(a * 255)}, ${o})`;
}
function fr(e, t, n, r = "none", i = 1) {
	let a = p(n);
	if (a <= 1e-5) return [
		0,
		0,
		0
	];
	let o = Math.max(0, t), s = p(A(Math.max(0, e[0]) * o) / a), c = p(A(Math.max(0, e[1]) * o) / a), l = p(A(Math.max(0, e[2]) * o) / a);
	if (r === "bright-core") {
		let e = ie([
			s * a,
			c * a,
			l * a
		], a, i);
		s = e[0] / a, c = e[1] / a, l = e[2] / a;
	}
	return [
		s,
		c,
		l
	];
}
function pr(e, t, n, r = 1) {
	let i = Math.max(p(r), 1e-6), a = p(p(n) / i), o = A(Math.max(...e) * Math.max(0, t) / i);
	return ft(.25, .75, o / Math.max(a, 1e-6)) * ft(.03125, .25, o);
}
function mr(e, t, n = !1) {
	return n ? lr(cr(e, 1, !0), t) : sr(e, t);
}
function hr(e, t, n, r = "none", i = 1, a = 1) {
	let o = p(n), s = Math.min(o, p(i));
	if (s <= 1e-5) return "rgba(0, 0, 0, 0)";
	let [c, l, u] = fr(e, t, o, r, a);
	return `rgba(${Math.round(c * 255)}, ${Math.round(l * 255)}, ${Math.round(u * 255)}, ${s})`;
}
function gr(e, t, n, r, i = "scene", a = t, o = "none", s = 1) {
	let c = p(t) * Math.max(0, n) * r.trailEmissionAlpha, l = D(r.intensity) / D(1.7), u = e.map((e) => Math.min(k(r.clamp), Math.max(0, e * c))), d = Math.max(...u);
	if (d <= 0) return "rgba(0, 0, 0, 0)";
	let f = tr(d, O(r.threshold), r.softKnee);
	if (f <= 0) return "rgba(0, 0, 0, 0)";
	let m = f / d * l, h = u.map((e) => e * m);
	if (i === "browser-overlay") {
		let e = p(a * l * r.trailEmissionAlpha);
		return hr(h, r.trailAlpha, e, o, s, t);
	}
	return i === "host-additive" ? dr(h, r.trailAlpha, a) : lr(h, r.trailAlpha);
}
function _r(e, t, n, r = 1) {
	let i = p(t) * Math.max(0, r) / Math.max(1, n);
	return `rgb(${Math.round(f(e[0] * i * 255, 0, 255))}, ${Math.round(f(e[1] * i * 255, 0, 255))}, ${Math.round(f(e[2] * i * 255, 0, 255))})`;
}
//#endregion
//#region src/engine-canvas-textures.js
var vr = null, yr = !1, br = null, xr = !1, Sr = /* @__PURE__ */ new Set(), Cr = null, wr = 0, Tr = !1, Er = null;
function Dr() {
	Er !== null && (clearTimeout(Er), Er = null);
}
function Or() {
	if (Sr.size === 0 || !vr && !br) return;
	for (let e of Sr) if (e.visible) {
		Dr();
		return;
	}
	if (wr > 0 || Er !== null) return;
	let e = setTimeout(() => {
		Er === e && (Er = null, jr(!0));
	}, 3e4);
	Er = e;
}
function kr() {
	Cr && !Cr.closed && (Sr.add(Cr), Dr(), Tr = !1);
}
function Ar(e) {
	if (e) {
		e.linearTextureRgb = e.linearTextureEnergyRgb = null, e.linearTextureCoverageFromSrgbRed && (e.linearTextureCoverage = null);
		for (let t of [e.linearTintFrames, e.roundedSceneFrames]) for (let e of t ?? []) e.image = null;
		e.roundedCoverages?.clear(), e.roundedCoverages = null;
	}
}
function jr(e = !1) {
	if (!(!e && Sr.size > 0)) {
		if (e) {
			for (let e of Sr) if (e.visible) {
				Tr = !1;
				return;
			}
		}
		if (Dr(), wr > 0) {
			Tr = !0;
			return;
		}
		e && Sr.clear(), Ar(vr), Ar(br), zr = null, Tr = !1;
	}
}
function Mr() {
	if (vr) return kr(), vr;
	if (yr) return null;
	let e = lt(y), t = y(), n = t.getContext("2d");
	return !e || !n ? (yr = !0, null) : (t.width = 128, t.height = 128, vr = {
		...e,
		canvas: t,
		context: n,
		linearTextureRgba: z,
		linearTextureCoverage: ot,
		linearTextureCoverageFromSrgbRed: !1,
		linearTextureRgb: null,
		linearTextureEnergyRgb: null,
		linearTintFrameCount: 2,
		linearTintFrames: null,
		linearTintUnavailable: !1
	}, kr(), vr);
}
function Nr() {
	if (br) return kr(), br;
	if (xr) return null;
	let e = He(y);
	if (!e) return xr = !0, null;
	let t = y(), n = y(), r = t.getContext("2d"), i = n.getContext("2d");
	return !r || !i ? (xr = !0, null) : (t.width = 512, t.height = 512, n.width = 512, n.height = 512, br = {
		...e,
		tintCanvas: t,
		tintContext: r,
		outputCanvas: n,
		outputContext: i,
		linearTextureRgba: R,
		linearTextureCoverage: null,
		linearTextureCoverageFromSrgbRed: !0,
		linearTextureRgb: null,
		linearTextureEnergyRgb: null,
		linearTintFrameCount: 1,
		linearTintFrames: null,
		linearTintUnavailable: !1
	}, kr(), br);
}
function Pr(e) {
	if (e.linearTextureEnergyRgb) return;
	let t = e.linearTextureRgba, n = t.length / 4, r = e.linearTextureCoverage ?? new Uint8Array(n), i = new Float32Array(n * 3), a = new Float32Array(n * 3);
	for (let n = 0, o = 0, s = 0; n < t.length; n += 4, o++, s += 3) {
		let c = e.linearTextureCoverageFromSrgbRed ? q(t[n]) : r[o] / 255;
		e.linearTextureCoverageFromSrgbRed && (r[o] = Math.round(p(c) * 255)), i[s] = q(t[n]), i[s + 1] = q(t[n + 1]), i[s + 2] = q(t[n + 2]), a[s] = i[s] * c, a[s + 1] = i[s + 1] * c, a[s + 2] = i[s + 2] * c;
	}
	e.linearTextureCoverage = r, e.linearTextureRgb = i, e.linearTextureEnergyRgb = a;
}
function Fr(e, t, n, r, i, a = 0) {
	let o = f(r * t - .5, 0, t - 1), s = f(i * t - .5, 0, t - 1), c = Math.floor(o), l = Math.floor(s), u = Math.min(t - 1, c + 1), d = Math.min(t - 1, l + 1), p = o - c, m = s - l, h = e[(l * t + c) * n + a], g = e[(l * t + u) * n + a], _ = e[(d * t + c) * n + a], v = e[(d * t + u) * n + a], y = h + (g - h) * p;
	return y + (_ + (v - _) * p - y) * m;
}
function Ir(e, t, n, r) {
	let i = f(n * t - .5, 0, t - 1), a = f(r * t - .5, 0, t - 1), o = Math.floor(i), s = Math.floor(a), c = Math.min(t - 1, o + 1), l = Math.min(t - 1, s + 1);
	e.topLeft = s * t + o, e.topRight = s * t + c, e.bottomLeft = l * t + o, e.bottomRight = l * t + c, e.horizontal = i - o, e.vertical = a - s;
}
function Lr(e, t, n, r = 0) {
	let i = e[n.topLeft * t + r], a = e[n.topRight * t + r], o = e[n.bottomLeft * t + r], s = e[n.bottomRight * t + r], c = i + (a - i) * n.horizontal;
	return c + (o + (s - o) * n.horizontal - c) * n.vertical;
}
var Rr = 4096, zr = null;
function Br() {
	if (zr) return zr;
	zr = new Float32Array(Rr);
	for (let e = 0; e < Rr; e++) zr[e] = A(e / 4095);
	return zr;
}
function Vr(e, t) {
	let n = [];
	try {
		for (let r = 0; r < t; r++) {
			let t = y();
			t.width = e, t.height = e;
			let r = t.getContext("2d");
			if (!r || typeof r.createImageData != "function" || typeof r.putImageData != "function") throw Error("Canvas ImageData is unavailable");
			n.push({
				canvas: t,
				context: r,
				image: r.createImageData(e, e),
				key: null
			});
		}
	} catch {
		for (let e of n) e.canvas.width = 0, e.canvas.height = 0;
		return null;
	}
	return n;
}
function Hr(e, t, n, r, i, a = 0, o = 0, s = null, c = !1) {
	let l = Math.max(0, Number(r) || 0), u = Math.max(0, Number(i) || 0), d = [
		0,
		1,
		2
	].map((e) => Math.max(0, Number(n[e]) || 0)), f = p(Number(o) || 0), m = p(Number(s?.roundness) || 0), h = s?.coverage ?? null, g = s?.useTextureAlpha === !0, _ = m > 0 && h !== null;
	if (l <= 1e-6 || u <= 1e-6 || Math.max(...d) <= 1e-6 || e.linearTintUnavailable) return null;
	if (!e.linearTintFrames && (e.linearTintFrames = Vr(t, e.linearTintFrameCount), !e.linearTintFrames)) return e.linearTintUnavailable = !0, null;
	Pr(e);
	let v = ((Number.isFinite(a) ? Math.trunc(a) : 0) % e.linearTintFrameCount + e.linearTintFrameCount) % e.linearTintFrameCount, y = e.linearTintFrames[v], b = [
		u,
		l,
		...d,
		f,
		m,
		g,
		c
	].join(",");
	if (y.key === b) return y.canvas;
	if (!y.image) try {
		y.image = y.context.createImageData(t, t);
	} catch {
		return e.linearTintUnavailable = !0, null;
	}
	let { context: x, image: S } = y, C = e.linearTextureEnergyRgb, w = e.linearTextureRgb, T = e.linearTextureCoverage, E = e.linearTextureRgba, D = Br(), O = v === 1, k = m > 0 ? {} : null, A = _ ? Xe(m) : 1, j = (e, t) => {
		let n = Math.round(p(e) * 4095);
		return D[n] / t;
	}, M = (e, t, n, r) => {
		let i = 1 + (Lr(w, 3, k, e) - 1) * p(t), a = (i + (1 - i) * m) * n;
		return j(a * d[e] * l, r);
	};
	x.setTransform(1, 0, 0, 1, 0, 0), x.globalAlpha = 1, x.globalCompositeOperation = "source-over", x.filter = "none", x.imageSmoothingEnabled = !1;
	for (let e = 0; e < t; e++) {
		let n = O ? t - 1 - e : e;
		for (let r = 0; r < t; r++) {
			let i = n * t + r, a = i * 3, o = i * 4, s = (e * t + r) * 4, v = g ? E[o + 3] / 255 : T[i] / 255, y = _ ? h[i] / 255 : v, b = Math.round(p(y) * 255);
			if (b === 0) {
				S.data[s] = 0, S.data[s + 1] = 0, S.data[s + 2] = 0, S.data[s + 3] = 0;
				continue;
			}
			let x = (r + .5) / t, w = (n + .5) / t;
			_ && (x = .5 + (x - .5) / A, w = .5 + (w - .5) / A), k && Ir(k, t, x, w);
			let D = _ ? (g ? Lr(E, 4, k, 3) : Lr(T, 1, k)) / 255 : v, O = b / 255 * u, N, P, F;
			if (m <= 0) {
				let e = 1;
				if (c) {
					let t = Math.max(d[0] * C[a] * l, d[1] * C[a + 1] * l, d[2] * C[a + 2] * l);
					e = Math.min(1, q(O * 255) / Math.max(t, 1e-6));
				}
				N = j(C[a] * d[0] * l * e, O), P = j(C[a + 1] * d[1] * l * e, O), F = j(C[a + 2] * d[2] * l * e, O);
			} else N = M(0, D, y, O), P = M(1, D, y, O), F = M(2, D, y, O);
			let te = Math.max(N, P, F), ne = ee * f * p(te);
			S.data[s] = Math.round(p(N + (te - N) * ne) * 255), S.data[s + 1] = Math.round(p(P + (te - P) * ne) * 255), S.data[s + 2] = Math.round(p(F + (te - F) * ne) * 255), S.data[s + 3] = b;
		}
	}
	return x.putImageData(S, 0, 0), x.globalCompositeOperation = "source-over", x.filter = "none", y.key = b, y.canvas;
}
function Ur(e, t = !1) {
	let n = Nr(), r = Math.max(0, ...e);
	if (!n || r <= 1e-5) return null;
	let i = e.map((e) => Math.round(p(e / r) * 255)), { tintCanvas: a, tintContext: o, outputCanvas: s, outputContext: c } = n;
	return o.setTransform(1, 0, 0, 1, 0, 0), o.globalAlpha = 1, o.globalCompositeOperation = "source-over", o.filter = "none", o.clearRect(0, 0, 512, 512), o.drawImage(t ? n.srgbColorCanvas : n.colorCanvas, 0, 0), o.globalCompositeOperation = "multiply", o.fillStyle = `rgb(${i[0]}, ${i[1]}, ${i[2]})`, o.fillRect(0, 0, 512, 512), c.setTransform(1, 0, 0, 1, 0, 0), c.globalAlpha = 1, c.globalCompositeOperation = "source-over", c.filter = `brightness(${Math.min(r, 255)})`, c.clearRect(0, 0, 512, 512), c.drawImage(a, 0, 0), c.filter = "none", c.globalCompositeOperation = "destination-in", c.drawImage(n.coverageCanvas, 0, 0), s;
}
function Wr(e, t) {
	let n = p(t);
	if (n <= 0) return null;
	if (e.roundedCoverages || (e.roundedCoverages = /* @__PURE__ */ new Map()), e.roundedCoverages.has(n)) return e.roundedCoverages.get(n);
	e.roundedCoverages.size >= 32 && e.roundedCoverages.delete(e.roundedCoverages.keys().next().value);
	let r = Qe(n);
	return e.roundedCoverages.set(n, r), r;
}
function Gr(e, t, n, r) {
	let i = p(n), a = Wr(e, i);
	if (!a || (e.roundedSceneFrames || (e.roundedSceneFrames = Vr(128, 2)), !e.roundedSceneFrames)) return null;
	let o = (Math.trunc(r) % 2 + 2) % 2, s = e.roundedSceneFrames[o], c = t.map((e) => Math.max(0, Number(e) || 0)), l = [i, ...c].join(",");
	if (s.key === l) return s.canvas;
	if (!s.image) try {
		s.image = s.context.createImageData(128, 128);
	} catch {
		return null;
	}
	Pr(e);
	let u = o === 1, d = e.linearTextureRgba, f = e.linearTextureRgb;
	for (let e = 0; e < 128; e++) {
		let t = u ? 127 - e : e;
		for (let n = 0; n < 128; n++) {
			let r = t * 128 + n, o = (e * 128 + n) * 4, l = a[r] / 255, [u, m] = Ye((n + .5) / 128, (t + .5) / 128, i), h = Fr(d, 128, 4, u, m, 3) / 255;
			for (let e = 0; e < 3; e++) {
				let t = 1 + (Fr(f, 128, 3, u, m, e) - 1) * p(h), n = t + (1 - t) * i;
				s.image.data[o + e] = Math.round(p(n * c[e]) * 255);
			}
			s.image.data[o + 3] = Math.round(p(l) * 255);
		}
	}
	return s.context.putImageData(s.image, 0, 0), s.key = l, s.canvas;
}
function Kr(e) {
	let t = Cr;
	return Cr = e, t;
}
function qr() {
	wr++;
}
function Jr(e) {
	Cr = e, wr--;
}
function Yr() {
	Tr && wr === 0 && jr(!0);
}
//#endregion
//#region src/trail-lifetime.js
function Xr(e, t, n) {
	let r = e.points, i = e.renderPoints ?? (e.renderPoints = []), a = t - n, o = e.renderPointCache, s = r.length && a > r[0].bornAt ? a : null;
	if (o && o.points === r && o.version === e.pointsVersion && o.length === r.length && o.first === r[0] && o.last === r.at(-1) && o.lifetimeMs === n && o.clipTime === s) return !1;
	if (r.length && r.at(-1).bornAt <= a) return r.length = 0, i.length = 0, Zr(e, a, n), !0;
	let c = 0;
	for (; c < r.length && r[c].bornAt < a;) c++;
	let l = !1;
	if (c === r.length) return l = r.length > 0 || i.length > 0, r.length = 0, i.length = 0, Zr(e, a, n), l;
	c > 1 && (r.splice(0, c - 1), c = 1, l = !0);
	let u = 0;
	if (c > 0 && r[c].bornAt > a) {
		let t = r[0], n = r[1], o = (a - t.bornAt) / (n.bornAt - t.bornAt), s = t.x + (n.x - t.x) * o, c = t.y + (n.y - t.y) * o, d = e.clippedPoint ?? (e.clippedPoint = {
			x: s,
			y: c,
			bornAt: a
		});
		l || (l = d.x !== s || d.y !== c || i[0] !== d), d.x = s, d.y = c, d.bornAt = a, i[u++] = d;
	}
	for (let e = c; e < r.length; e++) l || (l = i[u] !== r[e]), i[u++] = r[e];
	return l || (l = i.length !== u), i.length = u, Zr(e, a, n), l;
}
function Zr(e, t, n) {
	let r = e.renderPointCache ?? (e.renderPointCache = {}), i = e.points;
	r.points = i, r.version = e.pointsVersion, r.length = i.length, r.first = i[0], r.last = i.at(-1), r.lifetimeMs = n, r.clipTime = i.length && t > i[0].bornAt ? t : null;
}
function Y(e) {
	return e.renderPoints ?? e.points;
}
//#endregion
//#region src/native-bloom.js
function Qr(e) {
	return {
		energy: [
			0,
			0,
			0
		],
		transport: 0,
		moment: 0,
		threshold: O(e.threshold),
		clampMax: k(e.clamp),
		softKnee: e.softKnee
	};
}
function $r(e, t, n, r) {
	let i = Math.min(e.clampMax, Math.max(0, t[0])), a = Math.min(e.clampMax, Math.max(0, t[1])), o = Math.min(e.clampMax, Math.max(0, t[2])), s = Math.max(i, a, o);
	if (s <= 0 || n <= 0) return;
	let c = tr(s, e.threshold, e.softKnee) * n;
	e.energy[0] += i / s * c, e.energy[1] += a / s * c, e.energy[2] += o / s * c, e.transport += c, e.moment += r * c;
}
function ei(e, t, n) {
	let r = e * t / n, i = (r > 0 ? Math.min(Math.PI, 8 / Math.sqrt(r)) : Math.PI) / 32, a = 0;
	for (let e = 0; e <= 32; e++) {
		let t = e === 0 || e === 32 ? 1 : e % 2 == 0 ? 2 : 4;
		a += t * Math.exp(-r * (1 - Math.cos(e * i)));
	}
	return Math.exp(-((e - t) ** 2) / (2 * n)) * a * i / (3 * Math.PI);
}
function ti(e, t, n, r, i) {
	let a = D(i.intensity), o = e.filter((e) => e.transport > 0);
	if (a <= 0 || o.length === 0) return null;
	let s = Math.max(.1, Math.min(.75, i.resolutionScale)), c = Math.max(1, Math.floor(Math.max(t, n) * r * s)), l = Math.log2(c) + Math.max(0, Math.min(10, i.diffusion)) - 10, u = Math.max(1, Math.min(16, Math.floor(l))), d = .5 + l - Math.floor(l), f = [], p = [], m = 0;
	for (let e of o) {
		let t = e.radius ?? 0, n = e.radius === void 0 ? e.moment / e.transport * .5 : Math.max((e.width ?? 0) ** 2 / 12, t * t * .22);
		for (let i = 0; i < u; i++) {
			let o = 2 ** i / (s * r), c = e.blurScale ?? 1, l = o * o * (1 / 3 + d * d) * c * c * .85, u = Math.max(.25, n + l), h = Math.sqrt(u);
			if (f.push({
				source: e,
				radius: t,
				variance: u,
				weight: a / (2 * Math.PI * u)
			}), m = Math.max(m, t + h * 4), t > 0) for (let e = -3; e <= 3; e++) p.push(Math.max(0, t + e * h));
		}
	}
	let h = [];
	for (let e = 0; e <= 48; e++) p.push(m * (e / 48) ** 2);
	let g = [...new Set(p.map((e) => e / m))].sort((e, t) => e - t);
	for (let e of g) {
		let t = (m * e) ** 2, n = [
			0,
			0,
			0
		], r = 0;
		if (e < 1) for (let i of f) {
			let a = i.weight * (i.radius > 0 ? ei(m * e, i.radius, i.variance) : Math.exp(-t / (2 * i.variance)));
			for (let e = 0; e < 3; e++) n[e] += i.source.energy[e] * a;
			r += i.source.transport * a;
		}
		h.push({
			position: e,
			energy: n,
			transport: r
		});
	}
	return {
		radius: m,
		stops: h
	};
}
var ni = 384, ri = 7, ii = 16768, ai = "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";
function oi(e) {
	let t = globalThis.atob(e), n = new Uint8Array(t.length);
	for (let e = 0; e < t.length; e++) n[e] = t.charCodeAt(e);
	return n;
}
function si() {
	let e = Pe(oi(ai));
	if (e.length !== ii) throw Error("[BAClickFX] invalid Ring3 alpha payload");
	let t = /* @__PURE__ */ new Uint8Array(32768);
	for (let n = 0; n < 128; n++) {
		let r = e[256 + n];
		for (let i = 0; i < 256; i++) {
			let a = n * 256 + i, o = Math.round(e[i] * r / 255), s = e[ni + (a >> 1)];
			t[a] = o + (a & 1 ? s & 15 : s >> 4) - ri;
		}
	}
	return t;
}
function ci(e, t) {
	return Math.max(0, Math.min(t, e));
}
var li = si();
function ui(e, t) {
	let n = Math.max(0, Math.min(1, e)) * 256 - .5, r = Math.max(0, Math.min(1, t)) * 128 - .5, i = Math.floor(n), a = Math.floor(r), o = ci(i, 255), s = ci(i + 1, 255), c = ci(a, 127), l = ci(a + 1, 127), u = n - i, d = r - a, f = li[c * 256 + o], p = li[c * 256 + s], m = li[l * 256 + o], h = li[l * 256 + s], g = f + (p - f) * u;
	return (g + (m + (h - m) * u - g) * d) / 255;
}
//#endregion
//#region src/triangle-path.js
var di = Math.PI * 2;
function fi(e) {
	return Math.max(0, Math.min(1, Number(e) || 0));
}
function pi(e, t, n) {
	e.moveTo(t[0][0] * n, t[0][1] * n), e.lineTo(t[1][0] * n, t[1][1] * n), e.lineTo(t[2][0] * n, t[2][1] * n), e.closePath();
}
function mi(e) {
	let t = e.reduce((t, n, r) => {
		let i = e[(r + 1) % e.length];
		return t + n[0] * i[1] - i[0] * n[1];
	}, 0) >= 0 ? 1 : -1;
	return {
		normals: e.map((n, r) => {
			let i = e[(r + 1) % e.length], a = i[0] - n[0], o = i[1] - n[1], s = Math.max(1e-6, Math.hypot(a, o));
			return [t * o / s, -t * a / s];
		}),
		anticlockwise: t < 0
	};
}
function hi(e, t, n, r) {
	let i = fi(r);
	if (i <= 0) {
		pi(e, t, n);
		return;
	}
	let a = n * i * .5;
	if (i >= 1) {
		e.arc(0, 0, a, 0, di, !1), e.closePath();
		return;
	}
	let o = n * (1 - i), s = t.map((e) => [e[0] * o, e[1] * o]), { normals: c, anticlockwise: l } = mi(s), u = c.at(-1);
	e.moveTo(s[0][0] + u[0] * a, s[0][1] + u[1] * a);
	for (let t = 0; t < s.length; t++) {
		let n = s[t], r = c[(t + c.length - 1) % c.length], i = c[t], o = s[(t + 1) % s.length];
		e.arc(n[0], n[1], a, Math.atan2(r[1], r[0]), Math.atan2(i[1], i[0]), l), e.lineTo(o[0] + i[0] * a, o[1] + i[1] * a);
	}
	e.closePath();
}
var gi = null;
function _i() {
	if (!gi) {
		let e = /* @__PURE__ */ new Float64Array(1024), t = 0;
		for (let n = 0; n < 16; n++) for (let r = 0; r < 16; r++) {
			let i = (r + .5) / 16, a = (n + .5) / 16, o = (Math.floor(a * 512) * 512 + Math.floor(i * 512)) * 4;
			e[t++] = q(R[o]), e[t++] = q(R[o + 1]), e[t++] = q(R[o + 2]), e[t++] = (i * 2 - 1) ** 2 + (a * 2 - 1) ** 2;
		}
		gi = e;
	}
	return gi;
}
function vi(e, t, n) {
	let r = n.textureUvMax - n.textureUvMin;
	return ui(n.textureUvMin + r * p(e), n.textureUvMin + r * p(t));
}
function yi(e, t, n, r) {
	let i = vi(e, t, r);
	return i >= n ? i : 0;
}
function bi(e, t) {
	return t > 0 ? e : 1 - e;
}
function xi(e, t, n, r, i, a) {
	let o = e, s = t, c = vi(bi(o, i), n, a) >= r;
	for (let e = 0; e < 8; e++) {
		let e = (o + s) * .5;
		vi(bi(e, i), n, a) >= r === c ? o = e : s = e;
	}
	return (o + s) * .5;
}
function Si(e, t, n, r, i) {
	let a = Math.floor(r) + 1, o = new Float64Array(a), s = new Float64Array(a), c = new Uint8Array(a), l = null;
	for (let a = 0; a <= r; a++) {
		let u = a / r, d = yi(bi(u, i), n, t, e);
		o[a] = d, l !== null && l > 0 != d > 0 && (s[a] = xi((a - 1) / r, u, n, t, i, e), c[a] = l > 0 ? 1 : 2), l = d;
	}
	return {
		sampleCount: r,
		luminances: o,
		boundaries: s,
		transitions: c
	};
}
function Ci(e, t, n) {
	let i = Math.max(32, Ai(e)), a = e.dissolveDirection >= 0 ? 1 : -1;
	if (!r) return Si(e, t, n, i, a);
	let o = r.get(e);
	o || (o = /* @__PURE__ */ new Map(), r.set(e, o));
	let s = `${i}:${a}:${n}:${t}:${e.textureUvMin}:${e.textureUvMax}`, c = o.get(s);
	return c || (c = Si(e, t, n, i, a), o.set(s, c)), c;
}
function wi(n, r, ...i) {
	return {
		theme: t,
		key: `${n}:${e}:${r.join(":")}:${i.join(":")}`
	};
}
function Ti(e, t) {
	return r && t ? e.stopSequences?.get(t.theme)?.get(t.key) : null;
}
function Ei(e, t, n, r, i) {
	let a = i ? [] : null, o = t.sampleCount, s = (t, n) => {
		e.addColorStop(t, n), a && a.push(t, n);
	};
	for (let e = 0; e <= o; e++) {
		let i = e / o, a = t.luminances[e];
		if (t.transitions[e]) {
			let i = t.boundaries[e], a = r(n), o = r(0);
			t.transitions[e] === 1 ? (s(i, a), s(i, o)) : (s(i, o), s(i, a));
		}
		s(i, r(a));
	}
	return a;
}
function Di(e, t, n, i, a, o = null) {
	if (typeof e.createConicGradient != "function") return null;
	let s = e.createConicGradient(0, 0, 0), c = Ci(t, n, i), l = Ti(c, o);
	if (l) for (let e = 0; e < l.length; e += 2) s.addColorStop(l[e], l[e + 1]);
	else {
		let e = Ei(s, c, n, a, !!(r && o));
		if (e) {
			c.stopSequences ?? (c.stopSequences = /* @__PURE__ */ new Map());
			let t = c.stopSequences.get(o.theme);
			t || (t = /* @__PURE__ */ new Map(), c.stopSequences.set(o.theme, t)), t.set(o.key, e);
		}
	}
	return s;
}
function Oi(e, t, n, r, i, a, o) {
	let s = B * t, c = Math.max(Ai(i), Math.ceil(s)), l = i.dissolveDirection >= 0 ? 1 : -1;
	for (let s = 0; s < c; s++) {
		let u = s / c, d = (s + 1) / c, f = yi(bi((u + d) * .5, l), a, r, i);
		f <= 0 || (e.beginPath(), e.arc(0, 0, t, u * B, d * B, !1), e.lineCap = "butt", e.lineWidth = Math.max(.5, n), e.strokeStyle = o(f), e.stroke());
	}
}
function ki(e) {
	let t = Math.max(1, Math.round(e.radialSamples));
	return t === 1 && Math.round(e.arcSamples) === 64 ? 8 : t;
}
function Ai(e) {
	return Math.round(e.radialSamples) === 1 && Math.round(e.arcSamples) === 64 ? 96 : e.arcSamples;
}
function ji(e, t, n, r, i, a, o = null) {
	let s = ki(i), c = Math.max(0, t - n * .5), l = n / s;
	e.shadowBlur = 0, e.shadowColor = "transparent";
	for (let t = 0; t < s; t++) {
		let n = c + l * t, u = c + l * (t + 1), d = (t + .5) / s, f = Di(e, i, r, d, a, o);
		if (!f) {
			Oi(e, (n + u) * .5, l, r, i, d, a);
			continue;
		}
		e.beginPath(), e.arc(0, 0, u, 0, B, !1), e.arc(0, 0, n, B, 0, !0), e.closePath(), e.fillStyle = f, e.fill();
	}
}
function Mi(e, t, n, r) {
	let i = H(r.sizeKeys, t), a = e.radius * i * n, o = h(r.widthStart, r.widthEnd, t), s = a * r.bandToOuterRadius * o;
	return {
		radius: a - s * .5,
		width: s,
		threshold: p(H(r.dissolveKeys, t))
	};
}
function Ni(e, t, n, r, i, a = W, o = !0, s = null, c = "scene", l = !1, u = 1, d = "none", f = 1, p = "clear") {
	let m = a.rings, h = Mi(t, n, r, m);
	if (h.width <= .001) return;
	let g = s ?? J(m.colorKeys, n, m.hdrIntensity);
	e.save(), e.translate(t.x, t.y), e.rotate(t.rotation), ji(e, h.radius, h.width, h.threshold, m, (e) => {
		let t = i * e;
		if (c === "browser-overlay") {
			let e = o ? Math.min(1, q(t * 255) / Math.max(Math.max(...g) * t, 1e-6)) : 1;
			return hr(g, t * e, t, d, f, i);
		}
		return c === "host-additive" ? dr(g, t, t) : lr(g, t);
	}, wi(p, g, i, o, c, d, f)), e.restore();
}
function Pi(e, t, n, r, i, a = W, o = null) {
	let s = a.rings, c = a.bloom, l = Mi(t, n, r, s);
	if (l.width <= .001) return;
	let u = o ?? J(s.colorKeys, n, s.hdrIntensity);
	e.save(), e.translate(t.x, t.y), e.rotate(t.rotation), ji(e, l.radius, l.width, l.threshold, s, (e) => _r(u, i * e * c.ringEmissionAlpha, c.emissionRange, c.clickEmissionScale), wi("emission", u, i, c.ringEmissionAlpha, c.emissionRange, c.clickEmissionScale)), e.restore();
}
function Fi(e, t, n, r, i, a = W, o = !0, s = 1, c = "scene", l = "none", u = 1) {
	let d = a.disk, f = a.bloom, m = H(d.sizeKeys, n), h = d.radius * m * r;
	vt(d.colorKeys, n);
	let g = V(d.alphaKeys, n);
	if (h <= 0 || g <= 0) return;
	let _ = J(d.colorKeys, n, f.diskEmission), v = g * i, y = p(v), b;
	if (c === "browser-overlay") {
		y = Math.min(y, p(u));
		let e = Nr(), t = l === "bright-core" ? pr(_, i, v, i) : 0;
		e && y > 1e-6 && (b = Hr(e, 512, _, i, v, 0, t, null, o));
	} else if (c === "host-additive") {
		y = ur(_, i, v)[3];
		let e = Nr();
		e && (b = Hr(e, 512, _, i, y));
	} else b = Ur(_.map((e) => e / Math.max(g, 1e-5)));
	b && (e.save(), e.globalCompositeOperation = "source-over", e.translate(t.x, t.y), e.rotate(t.diskRotation), e.globalAlpha = y, e.shadowBlur = 0, e.drawImage(b, 0, 0, 512, 512, -h, -h, h * 2, h * 2), e.restore());
}
function Ii(e, t, n, r, i, a = W) {
	let o = a.disk, s = a.bloom, c = o.radius * H(o.sizeKeys, n) * r, l = Ur(J(o.colorKeys, n, s.diskEmission).map((e) => e * s.clickEmissionScale / s.emissionRange));
	c <= 0 || !l || (e.save(), e.translate(t.x, t.y), e.rotate(t.diskRotation), e.globalAlpha = p(i * s.diskEmissionAlpha), e.drawImage(l, 0, 0, 512, 512, -c, -c, c * 2, c * 2), e.restore());
}
function Li(e, t, n, r, i, a = W) {
	let o = a.disk, s = o.radius * H(o.sizeKeys, n) * r, c = V(o.alphaKeys, n) * i;
	if (s <= 0 || c <= 0) return;
	let l = Nr();
	l && (e.save(), e.globalCompositeOperation = "source-over", e.translate(t.x, t.y), e.rotate(t.diskRotation), e.globalAlpha = p(c), e.shadowBlur = 0, e.shadowColor = "transparent", e.drawImage(l.coverageCanvas, 0, 0, 512, 512, -s, -s, s * 2, s * 2), e.restore());
}
function Ri(e, t) {
	let n = t.textureFrames, r = Array.isArray(n) && n.length > 0 ? n.length : 2;
	return ((Number.isInteger(e.textureFrame) ? e.textureFrame : 0) % r + r) % r;
}
function zi(e, t) {
	let n = t.textureFrames;
	return !Array.isArray(n) || n.length === 0 ? [
		[0, -.58],
		[.52, .45],
		[-.52, .45]
	] : n[Ri(e, t)];
}
function Bi(e, t, n) {
	e.save(), n % 2 == 1 && (e.translate(0, 128), e.scale(1, -1)), e.drawImage(t, 0, 0), e.restore();
}
function Vi(e) {
	return p(e.roundness);
}
function Hi(e, t, n, r, i, a, o = 1, s = "scene", c = "none", l = 1, u = 1, d = 0) {
	let f = Mr();
	if (!f) return !1;
	let m = r.map((e) => e * Math.max(0, o)), h = s === "browser-overlay" || s === "host-additive", g = Wr(f, d), _ = g ? {
		coverage: g,
		roundness: d,
		useTextureAlpha: s === "scene"
	} : null, v = p(i), y;
	if (s === "browser-overlay") {
		v = Math.min(v, p(l));
		let e = c === "bright-core" ? pr(m, i, i, u) : 0;
		v > 1e-6 && (y = Hr(f, 128, m, i, i, a, e, _));
	} else if (s === "host-additive") v = ur(m, i, i)[3], y = Hr(f, 128, m, i, v, a, 0, _);
	else {
		let e = f.context, t = m.map((e) => Math.round(p(e) * 255));
		d > 0 && (y = Gr(f, m, d, a)), y || (e.setTransform(1, 0, 0, 1, 0, 0), e.globalAlpha = 1, e.globalCompositeOperation = "source-over", e.imageSmoothingEnabled = !0, e.clearRect(0, 0, 128, 128), Bi(e, f.colorCanvas, a), e.globalCompositeOperation = "multiply", e.fillStyle = `rgb(${t[0]}, ${t[1]}, ${t[2]})`, e.fillRect(0, 0, 128, 128), e.globalCompositeOperation = "destination-in", Bi(e, f.alphaCanvas, a), y = f.canvas);
	}
	return h && (!y || v <= 1e-5) ? !0 : (e.save(), e.translate(t.x, t.y), e.rotate(t.rotation), e.globalAlpha = v, e.shadowColor = "transparent", e.shadowBlur = 0, e.drawImage(y, -n * .5, -n * .5, n, n), e.restore(), !0);
}
function Ui(e, t, n, r, i = W, a = "scene", o = "none", s = 1) {
	let c = i.shards, l = p(t.ageMs / t.lifetimeMs), u = t.size * H(c.sizeKeys, l) * n, d = V(c.alphaKeys, l) * r, f = J(c.colorKeys, l, c.hdrIntensity, c.startColor), m = Ri(t, c), h = zi(t, c), g = Vi(c);
	u <= 0 || d <= 0 || Hi(e, t, u, f, d, m, 1, a, o, s, r, g) || (e.save(), e.translate(t.x, t.y), e.rotate(t.rotation), e.beginPath(), hi(e, h, u, c.roundness), e.fillStyle = a === "browser-overlay" ? hr(f, d, d, o, s, r) : a === "host-additive" ? dr(f, d, d) : lr(f, d), e.shadowColor = "transparent", e.shadowBlur = 0, e.fill(), e.restore());
}
function Wi(e, t, n, r, i = W) {
	let a = i.shards, o = p(t.ageMs / t.lifetimeMs), s = t.size * H(a.sizeKeys, o) * n, c = V(a.alphaKeys, o) * r, l = Ri(t, a), u = zi(t, a), d = Vi(a);
	s <= 0 || c <= 0 || Hi(e, t, s, [
		1,
		1,
		1
	], c, l, 1, "browser-overlay", "none", 1, r, d) || (e.save(), e.translate(t.x, t.y), e.rotate(t.rotation), e.beginPath(), hi(e, u, s, a.roundness), e.fillStyle = `rgba(255, 255, 255, ${p(c)})`, e.shadowColor = "transparent", e.shadowBlur = 0, e.fill(), e.restore());
}
function Gi(e, t, n, r, i = W) {
	let a = i.shards, o = i.bloom, s = p(t.ageMs / t.lifetimeMs), c = t.size * H(a.sizeKeys, s) * n, l = V(a.alphaKeys, s) * r, u = J(a.colorKeys, s, a.hdrIntensity, a.startColor), d = Ri(t, a), f = zi(t, a), m = Vi(a);
	c <= 0 || l <= 0 || Hi(e, t, c, u, l, d, 1 / Math.max(1, o.emissionRange), "scene", "none", 1, r, m) || (e.save(), e.translate(t.x, t.y), e.rotate(t.rotation), e.beginPath(), hi(e, f, c, a.roundness), e.fillStyle = _r(u, l, o.emissionRange), e.fill(), e.restore());
}
function Ki(e, t, n, r, i, a, o = !1, s = "scene", c = "none", l = 1) {
	let u = a.hit, d = u.radius * r, f = V(u.alphaKeys, n) * i, p = vt(u.colorKeys, n);
	f <= 0 || (e.save(), e.beginPath(), e.arc(t.x, t.y, d, 0, B), e.fillStyle = s === "browser-overlay" ? hr(cr(p, 1, !0), f, f, c, l, i) : s === "host-additive" ? dr(cr(p, 1, !0), f, f) : mr(p, f, o), e.fill(), e.restore());
}
function qi(e, t, n, r, i, a, o = !1, s = "scene", c = "none", l = 1) {
	let u = a.flare, d = u.radius * r, f = V(u.alphaKeys, n) * i, p = vt(u.colorKeys, n);
	if (!(f <= 0)) {
		e.save(), e.translate(t.x, t.y), e.strokeStyle = s === "browser-overlay" ? hr(cr(p, 1, !0), f, f, c, l, i) : s === "host-additive" ? dr(cr(p, 1, !0), f, f) : mr(p, f, o);
		for (let t = 0; t < u.rayCount; t++) {
			let n = B / u.rayCount * t, i = Math.cos(n) * d, a = Math.sin(n) * d;
			e.beginPath(), e.moveTo(0, 0), e.lineTo(i, a), e.lineWidth = 1.5 * r, e.stroke();
		}
		e.restore();
	}
}
//#endregion
//#region src/trail-texture.js
function Ji(e, t, n) {
	let r = new Uint8Array(t * n);
	for (let i = 0; i < t; i++) {
		let a = 0;
		for (let r = 0; r < n; r++) {
			let n = (r * t + i) * 3;
			a = Math.max(a, e[n], e[n + 1], e[n + 2]);
		}
		if (a !== 0) for (let o = 0; o < n; o++) {
			let n = (o * t + i) * 3, s = Math.max(e[n], e[n + 1], e[n + 2]);
			r[o * t + i] = Math.round(s / a * 255);
		}
	}
	return r;
}
var Yi = 3, Xi = 262144 * Yi, Zi = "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";
function Qi(e) {
	let t = globalThis.atob(e), n = new Uint8Array(t.length);
	for (let e = 0; e < t.length; e++) n[e] = t.charCodeAt(e);
	return n;
}
function $i(e, t) {
	let n = Pe(e, { out: new Uint8Array(t) });
	if (n.length !== t) throw Error("Invalid trail texture length");
	return n;
}
function ea(e, t, n) {
	let r = e + t - n, i = Math.abs(r - e), a = Math.abs(r - t), o = Math.abs(r - n);
	return i <= a && i <= o ? e : a <= o ? t : n;
}
function ta(e, t, n) {
	let r = $i(Qi(e), t), i = new Uint8Array(t), a = 512 * n;
	for (let e = 0; e < 512; e++) for (let t = 0; t < a; t++) {
		let o = e * a + t, s = t >= n ? i[o - n] : 0, c = e > 0 ? i[o - a] : 0, l = e > 0 && t >= n ? i[o - a - n] : 0;
		i[o] = r[o] + ea(s, c, l) & 255;
	}
	return i;
}
var na = ta(Zi, Xi, Yi), ra = Ji(na, 512, 512);
function ia(e, t) {
	let n = 262144, r = new Uint8Array(n * 4);
	for (let i = 0; i < n; i++) {
		let n = i * Yi, a = i * 4;
		r[a] = e[n], r[a + 1] = e[n + 1], r[a + 2] = e[n + 2], r[a + 3] = t[i];
	}
	return r;
}
var aa = ia(na, ra), oa = 17;
function sa(e) {
	return Math.min(1, Math.max(0, e));
}
function ca(e, t, n) {
	return e + (t - e) * n;
}
function la(e) {
	let t = sa(e);
	return t * t * t * (t * (t * 6 - 15) + 10);
}
function ua(e, t) {
	if (!Array.isArray(e) || e.length === 0) return 1;
	let n = sa(t);
	if (n <= e[0][0]) return sa(e[0][1]);
	for (let t = 1; t < e.length; t++) {
		let r = e[t - 1], i = e[t];
		if (n <= i[0]) {
			let e = i[0] - r[0], t = e > 0 ? (n - r[0]) / e : 1;
			return sa(ca(r[1], i[1], la(t)));
		}
	}
	return sa(e.at(-1)[1]);
}
function da(e, t) {
	let n = sa(e) * 511, r = sa(t) * 511, i = Math.floor(n), a = Math.floor(r), o = Math.min(511, i + 1), s = Math.min(511, a + 1), c = n - i, l = r - a;
	return ca(ca(ra[a * 512 + i], ra[a * 512 + o], c), ca(ra[s * 512 + i], ra[s * 512 + o], c), l) / 255;
}
function fa(e, t = oa, n = []) {
	let r = Math.max(2, Math.floor(t)), i = 1 - sa(e), a = n.pairs ?? (n.pairs = []);
	n.length = r;
	for (let e = 0; e < r; e++) {
		var o;
		let t = e / (r - 1), s = a[o = e] ?? (a[o] = [0, 0]);
		s[0] = t, s[1] = da(i, 1 - t), n[e] = s;
	}
	return n;
}
//#endregion
//#region src/engine-trail-geometry.js
var pa = 4, ma = 4;
function ha(e, t = !1, n = {}) {
	let r = 0, i = n.distances ?? (n.distances = []), a = t ? n.segmentLengths ?? (n.segmentLengths = []) : null;
	i[0] = 0, a && (a[0] = 0);
	for (let t = 1; t < e.length; t++) {
		let n = g(e[t - 1], e[t]);
		r += n, i[t] = r, a && (a[t] = n);
	}
	return n.totalLength = r, n;
}
function ga(e, t, n) {
	return e.x = t, e.y = n, e;
}
function _a(e, t, n = 0, r = 0, i = null, a = {}) {
	let o = Math.max(0, t) * .5, s = a.segments ?? (a.segments = []), c = a.caps ?? (a.caps = []), l = a.segmentPool ?? (a.segmentPool = []), u = a.capPool ?? (a.capPool = []);
	for (let t = o > 0 ? e.length : 1; t < (a.pointCount ?? 0); t++) {
		let e = l[t];
		e && (e.from = e.to = null, e.endJoin = null);
	}
	a.pointCount = e.length, s.length = e.length, s[0] = null, c.length = 0;
	let d = a.visibleSegments ?? (a.visibleSegments = /* @__PURE__ */ new Set());
	if (d.clear(), o <= 0) return s.fill(null), a;
	for (let t = 1; t < e.length; t++) {
		var f;
		let n = e[t - 1], r = e[t], a = r.x - n.x, c = r.y - n.y, u = i?.[t] ?? Math.hypot(a, c);
		if (u <= 1e-6) {
			let e = l[t];
			e && (e.from = e.to = null, e.endJoin = null), s[t] = null;
			continue;
		}
		let p = l[f = t] ?? (l[f] = {
			index: t,
			tangent: {},
			normal: {},
			boundaries: [
				{},
				{},
				{},
				{}
			]
		});
		p.endJoin = null;
		let m = p.tangent;
		m.x = a / u, m.y = c / u;
		let h = p.normal;
		h.x = -m.y, h.y = m.x;
		let g = h.x * o, _ = h.y * o;
		p.from = n, p.to = r, p.length = u, p.fromLeft = ga(p.boundaries[0], n.x + g, n.y + _), p.fromRight = ga(p.boundaries[1], n.x - g, n.y - _), p.toLeft = ga(p.boundaries[2], r.x + g, r.y + _), p.toRight = ga(p.boundaries[3], r.x - g, r.y - _), s[t] = p, d.add(t);
	}
	let p = Math.max(0, Math.floor(n));
	for (let t = 1; t < e.length - 1; t++) {
		let n = s[t], r = s[t + 1];
		if (!n || !r) continue;
		let i = n.tangent.x * r.tangent.y - n.tangent.y * r.tangent.x, a = n.tangent.x * r.tangent.x + n.tangent.y * r.tangent.y;
		if (Math.abs(i) <= 1e-6) continue;
		let c = e[t], l = i > 0 ? 1 : -1, u = -l, d = c.x + n.normal.x * o * l, f = c.y + n.normal.y * o * l, g = c.x + r.normal.x * o * l, _ = c.y + r.normal.y * o * l, v = ((g - d) * r.tangent.y - (_ - f) * r.tangent.x) / i, y = n.joinWork ?? (n.joinWork = {
			inner: {},
			outerArc: [],
			arcPool: []
		}), b = ga(y.inner, d + n.tangent.x * v, f + n.tangent.y * v), x = Math.hypot(b.x - c.x, b.y - c.y), S = (b.x - c.x) * n.tangent.x + (b.y - c.y) * n.tangent.y, C = (b.x - c.x) * r.tangent.x + (b.y - c.y) * r.tangent.y;
		if (!Number.isFinite(x) || x > o * pa || S < -n.length - 1e-6 || S > 1e-6 || C < -1e-6 || C > r.length + 1e-6) continue;
		let w = Math.atan2(i, a), T = Math.atan2(n.normal.y * u, n.normal.x * u), E = p + 1, D = y.outerArc;
		D.length = E + 1;
		for (let e = 0; e <= E; e++) {
			var m, h;
			let t = T + w * e / E;
			D[e] = ga((m = y.arcPool)[h = e] ?? (m[h] = {}), c.x + Math.cos(t) * o, c.y + Math.sin(t) * o);
		}
		l > 0 ? (n.toLeft = b, r.fromLeft = b, n.toRight = D[0], r.fromRight = D.at(-1)) : (n.toRight = b, r.fromRight = b, n.toLeft = D[0], r.fromLeft = D.at(-1)), y.nextSegmentIndex = r.index, y.innerSide = l > 0 ? "left" : "right", n.endJoin = y;
	}
	if (Math.floor(r) > 0) {
		let e = s.find((e) => e), t = null;
		for (let e = s.length - 1; e >= 1; e--) if (s[e]) {
			t = s[e];
			break;
		}
		if (e) {
			let t = u[0] ?? (u[0] = {
				position: "start",
				points: [],
				tip: {}
			});
			t.segmentIndex = e.index, t.pointIndex = e.index - 1, t.points[0] = e.fromLeft, t.points[1] = e.fromRight, t.points[2] = ga(t.tip, e.from.x - e.tangent.x * o, e.from.y - e.tangent.y * o), c.push(t);
		}
		if (t) {
			let e = u[1] ?? (u[1] = {
				position: "end",
				points: [],
				tip: {}
			});
			e.segmentIndex = t.index, e.pointIndex = t.index, e.points[0] = t.toLeft, e.points[1] = ga(e.tip, t.to.x + t.tangent.x * o, t.to.y + t.tangent.y * o), e.points[2] = t.toRight, c.push(e);
		}
	}
	return a;
}
function va(e, t, n, r) {
	e.meshCache || (e.meshCache = /* @__PURE__ */ new Map());
	let i = Math.max(0, Math.floor(r.numCornerVertices ?? 0)), a = Math.max(0, Math.floor(r.numCapVertices ?? 0)), o = `${n}:${i}:${a}`, s = e.meshCache.get(o);
	if (s) e.meshCache.delete(o);
	else if (e.meshCache.size >= ma) {
		let t = e.meshCache.keys().next().value;
		s = e.meshCache.get(t), e.meshCache.delete(t), s.version = -1;
	}
	return (!s || s.version !== e.version) && (C(s), s = _a(t, n, i, a, e.measurement.segmentLengths, s), s.version = e.version), e.meshCache.set(o, s), s;
}
//#endregion
//#region src/engine-trail.js
var ya = 8;
function ba(e) {
	for (let t = 1; t < e.length; t++) if (e[t].x !== e[t - 1].x || e[t].y !== e[t - 1].y) return !0;
	return !1;
}
function xa(e, t, n = null, r = n !== null, i = null, a = null) {
	var o, s, c;
	if (!i) {
		var l, u, d, f, p;
		i = a ?? {}, w(i), i.version = (i.version ?? 0) + 1, i.materialReady = !1, i.pointEnergies = i.segmentEnergies = i.segmentMaximumEnergies = null, i.pointTransverseProfiles = i.pointCoverageProfiles = null, i.segmentTransverseProfiles = i.segmentCoverageProfiles = null, i.pointCount = e.length, i.segmentCount = Math.max(0, e.length - 1);
		let n = ha(e, r, (l = i).measurement ?? (l.measurement = {})), o = (u = i).pointProgresses ?? (u.pointProgresses = []), s = (d = i).segmentProgresses ?? (d.segmentProgresses = []), c = (f = i).pointCoverageFactors ?? (f.pointCoverageFactors = []), m = (p = i).segmentCoverageFactors ?? (p.segmentCoverageFactors = []), h = t.coverageLongitudinalKeys;
		for (let t = 0; t < e.length; t++) {
			let e = n.totalLength > 0 ? n.distances[t] / n.totalLength : 0;
			o[t] = e, c[t] = ua(h, e);
		}
		for (let t = 1; t < e.length; t++) {
			let e = n.totalLength > 0 ? (n.distances[t - 1] + n.distances[t]) * .5 / n.totalLength : 0;
			s[t - 1] = e, m[t - 1] = ua(h, e);
		}
	}
	if (n === null) return i;
	let { measurement: m, pointProgresses: h, segmentProgresses: g } = i, _ = (o = i).materialWork ?? (o.materialWork = {}), v = i.pointEnergies = _.pointEnergies ?? (_.pointEnergies = []), y = i.segmentEnergies = _.segmentEnergies ?? (_.segmentEnergies = []), b = i.segmentMaximumEnergies = _.segmentMaximumEnergies ?? (_.segmentMaximumEnergies = []), x = i.segmentTransverseProfiles = _.segmentTransverseProfiles ?? (_.segmentTransverseProfiles = []), S = i.segmentCoverageProfiles = _.segmentCoverageProfiles ?? (_.segmentCoverageProfiles = []);
	i.pointTransverseProfiles = _.pointTransverseProfiles ?? (_.pointTransverseProfiles = []), i.pointCoverageProfiles = _.pointCoverageProfiles ?? (_.pointCoverageProfiles = []), (s = i).pointTransverseVersions ?? (s.pointTransverseVersions = []), (c = i).pointCoverageVersions ?? (c.pointCoverageVersions = []), i.materialVersion = (i.materialVersion ?? 0) + 1, i.materialReady = !0;
	let C = i.textureLongitudinalKeys = t.textureLongitudinalKeys;
	if (m.totalLength <= 0) return i;
	for (let r = 0; r < e.length; r++) {
		var T;
		Sa(h[r], t, n, C, v[T = r] ?? (v[T] = [
			0,
			0,
			0
		]));
	}
	for (let r = 1; r < e.length; r++) {
		let e = r - 1, i = g[e], a = Sa(i, t, n, C, y[e] ?? (y[e] = [
			0,
			0,
			0
		]));
		b[e] = Math.max(...v[e], ...a, ...v[r]), x[e] = Ta(i, t, C, x[e]), S[e] = fa(i, void 0, S[e]);
	}
	return i;
}
function Sa(e, t, n, r = t.textureLongitudinalKeys, i = [
	0,
	0,
	0
]) {
	let a = V(r, e), o = Ca(e, t, n, i);
	for (let e = 0; e < 3; e++) i[e] = o[e] * a;
	return i;
}
function Ca(e, t, n, r = [
	0,
	0,
	0
]) {
	return cr(vt(t.gradient, e, r), n, !1, r);
}
function wa(e, t, n, r) {
	var i;
	let a = (i = e.pairs ?? (e.pairs = []))[t] ?? (i[t] = [0, 0]);
	a[0] = n, a[1] = r, e[t] = a;
}
function Ta(e, t, n = t.textureLongitudinalKeys, r = []) {
	let i = t.textureTransverseProfileKeys;
	if (!Array.isArray(i) || i.length === 0) return wa(r, 0, 0, 1), wa(r, 1, 1, 1), r.length = 2, r;
	let a = p(e), o = i[0], s = i[0], c = 0;
	for (let e = 1; e < i.length; e++) {
		if (s = i[e], a <= s[0]) {
			o = i[e - 1];
			let t = s[0] - o[0];
			c = t > 0 ? (a - o[0]) / t : 1;
			break;
		}
		o = s, c = 0;
	}
	let l = V(n, o[0]), u = V(n, s[0]), d = V(n, a), f = r.centerToEdge ?? (r.centerToEdge = []);
	f.length = o[1].length;
	for (let e = 0; e < o[1].length; e++) {
		let t = h(o[1][e] * l, s[1][e] * u, p(c));
		f[e] = d > 1e-7 ? p(t / d) : 0;
	}
	let m = f.length - 1, g = 0;
	for (let e = m; e >= 0; e--) wa(r, g++, (m - e) / (m * 2), f[e]);
	for (let e = 1; e <= m; e++) wa(r, g++, .5 + e / (m * 2), f[e]);
	return r.length = g, r;
}
function Ea(n, r, i, a, o, s) {
	if (!o.gradientPurpose || typeof r.getTransform != "function") return null;
	let c = r.getTransform(), l = [
		i.version,
		i.materialVersion,
		i.pointEnergies,
		i.segmentEnergies,
		i.pointTransverseProfiles,
		i.segmentTransverseProfiles,
		i.pointCoverageProfiles,
		i.segmentCoverageProfiles,
		a,
		e,
		t,
		s,
		o.alpha,
		o.materialIntensity,
		o.outputCompositing,
		o.overlayColorCompensation,
		o.overlayAlphaLimit,
		o.globalOpacity,
		r.canvas.width,
		r.canvas.height,
		c.a,
		c.b,
		c.c,
		c.d,
		c.e,
		c.f,
		...o.gradientParameters ?? []
	], u = n.canvasGradientCache ?? (n.canvasGradientCache = []), d = u.findIndex((e) => e.context === r && e.purpose === o.gradientPurpose), f = d < 0 ? null : u.splice(d, 1)[0];
	if ((!f || !f.signature.every((e, t) => Object.is(e, l[t])) || f.signature.length !== l.length) && (f && (f.segments.clear(), f.caps.clear()), f = {
		context: r,
		purpose: o.gradientPurpose,
		signature: l,
		segments: /* @__PURE__ */ new Map(),
		caps: /* @__PURE__ */ new Map()
	}), u.push(f), u.length > ya) {
		let e = u.shift();
		e.segments.clear(), e.caps.clear(), e.context = null, e.signature = null;
	}
	return f;
}
function Da(e, t, n, r, i, a, o) {
	let s = e?.get(t);
	if (s && s.x1 === r.x && s.y1 === r.y && s.x2 === i.x && s.y2 === i.y) return s.gradient;
	let c = ka(n, r, i, a, o);
	return e?.set(t, {
		gradient: c,
		x1: r.x,
		y1: r.y,
		x2: i.x,
		y2: i.y
	}), c;
}
function Oa(e) {
	return Array.isArray(e) && e.length >= 2 ? e : [[0, 1], [1, 1]];
}
function ka(e, t, n, r, i) {
	let a = e.createLinearGradient(t.x, t.y, n.x, n.y);
	for (let [e, t] of Oa(r)) a.addColorStop(p(e), i(t, e));
	return a;
}
function Aa(e, t, n, r, i, a = null) {
	let o = Da(a, t, e, t.fromLeft, t.fromRight, r, i);
	if (e.beginPath(), e.moveTo(t.fromLeft.x, t.fromLeft.y), !n) e.lineTo(t.toLeft.x, t.toLeft.y), e.lineTo(t.toRight.x, t.toRight.y);
	else if (n.innerSide === "left") {
		e.lineTo(n.inner.x, n.inner.y);
		for (let t = n.outerArc.length - 1; t >= 0; t--) {
			let r = n.outerArc[t];
			e.lineTo(r.x, r.y);
		}
	} else {
		for (let t of n.outerArc) e.lineTo(t.x, t.y);
		e.lineTo(n.inner.x, n.inner.y);
	}
	e.lineTo(t.fromRight.x, t.fromRight.y), e.closePath(), e.fillStyle = o, e.fill();
}
function ja(e, t, n, r, i = null) {
	let a = t.points[0], o = Da(i, t, e, a, t.position === "start" ? t.points[1] : t.points[2], n, r);
	e.beginPath(), e.moveTo(t.points[0].x, t.points[0].y), e.lineTo(t.points[1].x, t.points[1].y), e.lineTo(t.points[2].x, t.points[2].y), e.closePath(), e.fillStyle = o, e.fill();
}
function Ma(e, t, n, r) {
	return e.pointEnergies?.[t] ? e.pointEnergies[t] : Sa(e.measurement.distances[t] / e.measurement.totalLength, n, r);
}
function Na(e, t, n) {
	let r = e.pointTransverseProfiles;
	if (r?.[t] && e.pointTransverseVersions?.[t] === e.materialVersion) return r[t];
	let i = Ta(e.measurement.distances[t] / e.measurement.totalLength, n, e.textureLongitudinalKeys, r?.[t]);
	return r && (r[t] = i, (e.pointTransverseVersions ?? (e.pointTransverseVersions = []))[t] = e.materialVersion), i;
}
function Pa(e, t, n) {
	let r = e.pointCoverageFactors?.[t];
	if (Number.isFinite(r)) return r;
	let i = e.pointProgresses?.[t] ?? e.measurement.distances[t] / e.measurement.totalLength;
	return ua(n.coverageLongitudinalKeys, i);
}
function Fa(e, t) {
	let n = e.pointCoverageProfiles;
	if (n?.[t] && e.pointCoverageVersions?.[t] === e.version) return n[t];
	let r = fa(e.pointProgresses?.[t] ?? e.measurement.distances[t] / e.measurement.totalLength, void 0, n?.[t]);
	return n && (n[t] = r, (e.pointCoverageVersions ?? (e.pointCoverageVersions = []))[t] = e.version), r;
}
function Ia(e, t, n, r, i, a, o, s = 1, c = t.length - 1) {
	let l = n.measurement;
	if (l.totalLength <= 0) return;
	e.save(), e.shadowBlur = 0, e.shadowColor = "transparent";
	let u = va(n, t, o.scaledWidth ?? o.width * r, a), d = Ea(u, e, n, a, o, i), p = f(Math.floor(s), 1, t.length - 1), m = f(Math.floor(c), p, t.length - 1), h = o.colorAtIntensity ?? ((e, t, n, r) => {
		let a = o.alpha * i * t, s = o.alpha * i * n * r;
		return o.outputCompositing === "browser-overlay" ? hr(e, a, s, o.overlayColorCompensation, o.overlayAlphaLimit, o.globalOpacity ?? i) : o.outputCompositing === "host-additive" ? dr(e, a, s) : lr(e, a);
	});
	for (let t = p; t <= m; t++) {
		let r = u.segments[t];
		if (!r) continue;
		let i = (l.distances[t - 1] + l.distances[t]) * .5 / l.totalLength, s = n.segmentEnergies?.[t - 1] ?? Sa(i, a, o.materialIntensity), c = n.segmentTransverseProfiles?.[t - 1] ?? Ta(i, a), f = n.segmentCoverageProfiles?.[t - 1] ?? fa(i), p = n.segmentCoverageFactors?.[t - 1] ?? ua(a.coverageLongitudinalKeys, i);
		Aa(e, r, r.endJoin?.nextSegmentIndex <= m ? r.endJoin : null, c, (e, t) => h(s, e, V(f, t), p), d?.segments);
	}
	for (let t of u.caps) {
		if (t.segmentIndex < p || t.segmentIndex > m) continue;
		let r = Ma(n, t.pointIndex, a, o.materialIntensity), i = Na(n, t.pointIndex, a), s = Fa(n, t.pointIndex), c = Pa(n, t.pointIndex, a);
		ja(e, t, i, (e, t) => h(r, e, V(s, t), c), d?.caps);
	}
	e.restore();
}
function La(e) {
	return Array.isArray(e) && e.some((e) => e > 0);
}
function Ra(e, t) {
	let n = e.measurement.segmentLengths, r = e.segmentEnergies, i = e.pointCount ?? n?.length;
	if (!n || !Array.isArray(r) || n.length < i || r.length < i - 1) return !0;
	let a = null, o = null;
	for (let e = 1; e < i; e++) {
		if (n[e] <= 1e-6) continue;
		a === null && (a = e - 1), o = e;
		let t = r[e - 1];
		if (!Array.isArray(t) || La(t)) return !0;
	}
	if (a === null || !(Math.floor(t.numCapVertices ?? 0) > 0)) return !1;
	let s = e.pointEnergies?.[a], c = e.pointEnergies?.[o];
	return !Array.isArray(s) || !Array.isArray(c) || La(s) || La(c);
}
function za(e, t, n, r, i, a, o, s, c = "scene", l = "none", u = 1) {
	if (n.measurement.totalLength <= 0 || i <= 0 || o.trailAlpha <= 0 || o.trailEmission <= 0 || o.trailEmissionAlpha <= 0 || o.intensity <= 0 || typeof e.filter != "string" || !s?.context || !Ra(n, a)) return;
	let d = -1;
	for (let e = 0; e < (n.segmentCount ?? n.segmentEnergies.length); e++) if (n.segmentEnergies[e].some((e) => e !== 0)) {
		d = e;
		break;
	}
	let f = n.pointEnergies[0]?.every((e) => e === 0) === !0 && d >= 0 ? d + 1 : 1, p = Math.max(.5, a.geometryWidth * o.trailCoverageScale), m = Math.max(0, a.outerGlowWidth * r * .65), h = p * r * .5, g = Math.ceil(m * 3 + h + 2), _ = Infinity, v = Infinity, y = -Infinity, b = -Infinity, x = f - 1;
	for (let e = x; e < t.length; e++) {
		let n = t[e];
		_ = Math.min(_, n.x), v = Math.min(v, n.y), y = Math.max(y, n.x), b = Math.max(b, n.y);
	}
	let S = Math.floor(_ - g), C = Math.floor(v - g), w = Math.max(1, Math.ceil(y + g) - S), T = Math.max(1, Math.ceil(b + g) - C), E = Math.max(1, s.dpr || 1), D = Math.max(1, Math.ceil(w * E)), O = Math.max(1, Math.ceil(T * E)), k = s.canvas, A = s.context, j = Math.max(k.width, 2 ** Math.ceil(Math.log2(D))), M = Math.max(k.height, 2 ** Math.ceil(Math.log2(O)));
	(k.width !== j || k.height !== M) && (k.width = j, k.height = M), A.setTransform(1, 0, 0, 1, 0, 0), A.clearRect(0, 0, D, O), A.setTransform(E, 0, 0, E, -S * E, -C * E), A.globalCompositeOperation = "lighter", A.filter = "none", Ia(A, t, n, r, i, a, {
		width: p,
		gradientPurpose: "native-bloom",
		gradientParameters: [
			o,
			c,
			l,
			u
		],
		materialIntensity: o.trailEmission,
		colorAtIntensity: (e, t, n, r) => gr(e, i, t, o, c, i * n * r, l, u)
	}, f), e.save(), e.filter = `blur(${m * E}px)`, e.shadowBlur = 0, e.shadowColor = "transparent", e.drawImage(k, 0, 0, D, O, S, C, w, T), e.restore();
}
function Ba(e, t, n, r, i = W, a = !0, o = null, s = null, c = !1, l = "scene", u = "none", d = 1) {
	let f = i.trail, p = i.bloom, m = r * (f.trailOpacity ?? 1), h = s ?? xa(t, f, p.trailEmission);
	a && za(e, t, h, n, m, f, p, o, l, u, d), Ia(e, t, h, n, m, f, {
		width: f.width,
		alpha: 1,
		gradientPurpose: "clear",
		materialIntensity: p.trailEmission,
		outputCompositing: l,
		overlayColorCompensation: u,
		overlayAlphaLimit: d
	});
}
function Va(e, t, n, r, i = W, a = null, o = 1, s = t.length - 1) {
	let c = i.trail, l = r * (c.trailOpacity ?? 1), u = a ?? xa(t, c, 1);
	u.measurement.totalLength <= 0 || l <= 0 || Ia(e, t, u, n, 1, c, {
		width: c.width,
		gradientPurpose: "coverage",
		gradientParameters: [l],
		colorAtIntensity: (e, t, n, r) => `rgba(255, 255, 255, ${p(l * n * r)})`
	}, o, s);
}
function Ha(e, t, n, r, i = W, a = null, o = 1, s = t.length - 1) {
	let c = i.trail, l = i.bloom, u = r * (c.trailOpacity ?? 1) * l.trailEmissionAlpha, d = a ?? xa(t, c, l.trailEmission);
	if (d.measurement.totalLength <= 0 || u <= 0) return;
	let p = Math.max(.5, c.geometryWidth * n * l.trailCoverageScale), m = f(Math.floor(o), 1, t.length - 1), h = f(Math.floor(s), m, t.length - 1);
	Ia(e, t, d, n, 1, c, {
		scaledWidth: p,
		alpha: 1,
		gradientPurpose: "emission",
		gradientParameters: [u, l.emissionRange],
		materialIntensity: l.trailEmission,
		colorAtIntensity: (e, t) => _r(e, u * t, l.emissionRange)
	}, m, h);
}
function Ua(e, t, n, r, i) {
	e._addTrailMeshTriangle(t.fromLeft, n, 1, t.toLeft, r, 1, t.toRight, r, 0, i), e._addTrailMeshTriangle(t.fromLeft, n, 1, t.toRight, r, 0, t.fromRight, n, 0, i);
}
function Wa(e, t, n, r) {
	let i = +(t.innerSide === "left"), a = 1 - i;
	for (let o = 1; o < t.outerArc.length; o++) e._addTrailMeshTriangle(t.inner, n, i, t.outerArc[o - 1], n, a, t.outerArc[o], n, a, r);
}
function Ga(e, t, n, r, i) {
	for (let a of t.caps) {
		if (!n.has(a.segmentIndex)) continue;
		let t = r[a.pointIndex];
		e._addTrailMeshTriangle(a.points[0], t, 1, a.points[1], t, a.position === "start" ? 0 : .5, a.points[2], t, a.position === "start" ? .5 : 0, i);
	}
}
function Ka(e, t, n, r, i) {
	for (let a = 1; a < t.segments.length; a++) {
		let o = t.segments[a]?.endJoin;
		o && n.has(a) && n.has(o.nextSegmentIndex) && Wa(e, o, r[a], i);
	}
}
function qa(n, r, i, a) {
	let o = n.gpuPointCache;
	if (o && o.version === n.version && o.trailCfg === i && o.materialIntensity === a && o.hueShift === e && o.relativeTheme === t) return o.samples;
	let s = o ?? {
		samples: [],
		pool: []
	}, c = s.samples;
	c.length = r.length;
	for (let e = 0; e < r.length; e++) {
		var l, u;
		let t = n.pointProgresses?.[e] ?? n.measurement.distances[e] / n.measurement.totalLength, r = (l = s.pool)[u = e] ?? (l[u] = { color: [
			0,
			0,
			0
		] });
		c[e] = r, r.u = 1 - t, Ca(t, i, a, r.color), r.coverage = Pa(n, e, i);
	}
	return s.version = n.version, s.trailCfg = i, s.materialIntensity = a, s.hueShift = e, s.relativeTheme = t, n.gpuPointCache = s, c;
}
function Ja(e, t, n, r, i = W, a = null) {
	let o = i.trail, s = i.bloom, c = r * (o.trailOpacity ?? 1), l = a ?? xa(t, o, s.trailEmission), u = o.width * n;
	if (l.measurement.totalLength <= 0 || c <= 0 || u <= 0) return;
	let d = va(l, t, u, o);
	if (!d.visibleSegments) {
		d.visibleSegments = /* @__PURE__ */ new Set();
		for (let e = 1; e < t.length; e++) d.segments[e] && d.visibleSegments.add(e);
	}
	let f = d.visibleSegments, p = qa(l, t, o, s.trailEmission);
	for (let t of f) {
		let n = d.segments[t];
		Ua(e, n, p[t - 1], p[t], c);
	}
	Ka(e, d, f, p, c), Ga(e, d, f, p, c);
}
//#endregion
//#region src/engine-particles.js
function Ya(e, t, n = W.rings) {
	return h(_t(n.angularVelocityMinKeys, t), _t(n.angularVelocityMaxKeys, t), e) * n.angularVelocityMultiplier * n.rotationDirection;
}
var Xa = class {
	constructor(e, t, n, r = null) {
		this.fx = n, this.x = e, this.y = t, this.ageMs = 0, this.lastUpdateTimeMs = Number.isFinite(r) ? r : null, this.diskRotation = gt(0, B), this.rings = [];
		let i = n.rings;
		for (let n = 0; n < i.count; n++) {
			let n = Math.random();
			this.rings.push({
				x: e,
				y: t,
				radius: gt(i.radiusMin, i.radiusMax),
				rotation: gt(0, B),
				angularBlend: n,
				angularVelocity: Ya(n, 0, i)
			});
		}
	}
	update(e) {
		let t = this.fx.rings, n = this.ageMs;
		this.ageMs += e;
		for (let r of this.rings) {
			let i = (n + this.ageMs) * .5 / t.lifetimeMs;
			r.angularVelocity = Ya(r.angularBlend, i, t), r.rotation += r.angularVelocity * (e / 1e3);
		}
	}
	updateTo(e) {
		if (!Number.isFinite(e) || !Number.isFinite(this.lastUpdateTimeMs)) return;
		let t = Math.max(0, e - this.lastUpdateTimeMs);
		t <= 0 || (this.lastUpdateTimeMs = e, this.update(t));
	}
	drawAdditiveBase(e, t, n, r = !1, i = "scene", a = "none", o = 1) {
		let s = this.ageMs / this.fx.hit.lifetimeMs;
		this.fx.hit.enabled && s < 1 && Ki(e, this, s, t, n, this.fx, r, i, a, o);
		let c = this.ageMs / this.fx.flare.lifetimeMs;
		this.fx.flare.enabled && c < 1 && qi(e, this, c, t, n, this.fx, r, i, a, o);
	}
	drawDiskLayer(e, t, n, r = !0, i = 1, a = "scene", o = "none", s = 1) {
		let c = this.ageMs / this.fx.disk.lifetimeMs;
		c < 1 && Fi(e, this, c, t, n, this.fx, r, i, a, o, s);
	}
	drawBase(e, t, n, r = !0, i = "scene", a = 1, o = "none", s = 1) {
		this.drawAdditiveBase(e, t, n, !1, i, o, s), this.drawDiskLayer(e, t, n, r, a, i, o, s);
	}
	drawRings(e, t, n, r = !0, i = 1, a = "scene", o = !1, s = "none", c = 1) {
		let l = this.ageMs / this.fx.rings.lifetimeMs;
		if (l < 1) {
			let u = J(this.fx.rings.colorKeys, l, this.fx.rings.hdrIntensity);
			for (let d of this.rings) Ni(e, d, l, t, n, this.fx, r, u, a, o, i, s, c);
		}
	}
	draw(e, t, n, r = !0, i = "scene", a = 1, o = "none", s = 1) {
		this.drawBase(e, t, n, r, i, a, o, s), this.drawRings(e, t, n, r, a, i, !1, o, s);
	}
	drawBloom(e, t, n) {
		if (this.fx.bloom.clickEmissionScale <= 0) return;
		let r = this.ageMs / this.fx.disk.lifetimeMs;
		r < 1 && Ii(e, this, r, t, n, this.fx);
		let i = this.ageMs / this.fx.rings.lifetimeMs;
		if (i < 1) {
			let r = J(this.fx.rings.colorKeys, i, this.fx.rings.hdrIntensity);
			for (let a of this.rings) Pi(e, a, i, t, n, this.fx, r);
		}
	}
	drawBloomCoverage(e, t, n) {
		let r = this.ageMs / this.fx.disk.lifetimeMs;
		r < 1 && Li(e, this, r, t, n, this.fx);
		let i = this.ageMs / this.fx.rings.lifetimeMs;
		if (!(i >= 1)) for (let r of this.rings) Ni(e, r, i, t, n, this.fx, !1, [
			1,
			1,
			1
		], "browser-overlay", !1, 1, "none", 1, "coverage");
	}
	appendCanvasSceneCoverage(e, t, n) {
		let r = this.ageMs / this.fx.disk.lifetimeMs;
		if (r >= 1) return;
		let i = this.fx.disk, a = i.radius * H(i.sizeKeys, r) * t, o = V(i.alphaKeys, r) * n;
		e.addCoverageDisk(this.x, this.y, a, o, this.diskRotation);
	}
	appendWebGLSceneDiskLayer(e, t, n) {
		let r = this.ageMs / this.fx.disk.lifetimeMs;
		if (r >= 1) return;
		let i = this.fx.disk, a = this.fx.bloom, o = i.radius * H(i.sizeKeys, r) * t, s = J(i.colorKeys, r, a.diskEmission), c = V(i.alphaKeys, r);
		e.addAlphaBlendDisk(this.x, this.y, o, s, n, c, this.diskRotation);
	}
	appendWebGLSceneAdditiveLayer(e, t, n) {
		let r = this.ageMs / this.fx.hit.lifetimeMs;
		if (this.fx.hit.enabled && r < 1) {
			let i = this.fx.hit, a = V(i.alphaKeys, r) * n;
			e.addSolidDisk(this.x, this.y, i.radius * t, cr(vt(i.colorKeys, r), 1, !0), a);
		}
		let i = this.ageMs / this.fx.flare.lifetimeMs;
		if (this.fx.flare.enabled && i < 1) {
			let r = this.fx.flare, a = V(r.alphaKeys, i) * n, o = cr(vt(r.colorKeys, i), 1, !0), s = r.radius * t;
			for (let n = 0; n < r.rayCount; n++) {
				let i = B / r.rayCount * n;
				e.addTrailSegment({
					x: this.x,
					y: this.y
				}, {
					x: this.x + Math.cos(i) * s,
					y: this.y + Math.sin(i) * s
				}, 1.5 * t, o, a);
			}
		}
		let a = this.ageMs / this.fx.rings.lifetimeMs;
		if (a >= 1) return;
		let o = this.fx.rings, s = J(o.colorKeys, a, o.hdrIntensity), c = o.dissolveDirection >= 0 ? 1 : -1;
		for (let r of this.rings) {
			let i = Mi(r, a, t, o);
			e.addDissolveRing(r.x, r.y, i.radius, i.width, r.rotation, o.radialSamples, o.arcSamples, s, n, i.threshold, o.textureUvMin, o.textureUvMax, c);
		}
	}
	appendWebGLBloom(e, t, n) {
		if (this.fx.bloom.clickEmissionScale <= 0) return;
		let r = this.ageMs / this.fx.disk.lifetimeMs;
		if (r < 1) {
			let i = this.fx.disk, a = this.fx.bloom, o = i.radius * H(i.sizeKeys, r) * t, s = n * a.diskEmissionAlpha * a.clickEmissionScale, c = J(i.colorKeys, r, a.diskEmission);
			e.addDisk(this.x, this.y, o, c, s, this.diskRotation);
		}
		let i = this.ageMs / this.fx.rings.lifetimeMs;
		if (i >= 1) return;
		let a = this.fx.rings, o = this.fx.bloom, s = J(a.colorKeys, i, a.hdrIntensity), c = a.dissolveDirection >= 0 ? 1 : -1;
		for (let r of this.rings) {
			let l = Mi(r, i, t, a);
			e.addRing(r.x, r.y, l.radius, l.width, r.rotation, a.radialSamples, a.arcSamples, s, n * o.ringEmissionAlpha * o.clickEmissionScale, (e, t) => yi(c > 0 ? e : 1 - e, t, l.threshold, a));
		}
	}
	get dead() {
		let e = this.fx.disk.lifetimeMs;
		return this.fx.hit.enabled && (e = Math.max(e, this.fx.hit.lifetimeMs)), this.fx.flare.enabled && (e = Math.max(e, this.fx.flare.lifetimeMs)), this.rings.length > 0 && (e = Math.max(e, this.fx.rings.lifetimeMs)), this.ageMs >= e;
	}
}, Za = class {
	constructor(e) {
		Object.assign(this, e), this.ageMs = 0, this.lastUpdateTimeMs = Number.isFinite(e.lastUpdateTimeMs) ? e.lastUpdateTimeMs : null;
	}
	update(e) {
		let t = e / 1e3;
		this.ageMs += e, this.x += this.velocityX * t, this.y += this.velocityY * t;
	}
	updateTo(e) {
		if (!Number.isFinite(e) || !Number.isFinite(this.lastUpdateTimeMs)) return;
		let t = Math.max(0, e - this.lastUpdateTimeMs);
		t <= 0 || (this.lastUpdateTimeMs = e, this.update(t));
	}
	draw(e, t, n, r = W, i = "scene", a = "none", o = 1) {
		Ui(e, this, t, n, r, i, a, o);
	}
	drawBloom(e, t, n, r = W) {
		Gi(e, this, t, n, r);
	}
	drawBloomCoverage(e, t, n, r = W) {
		Wi(e, this, t, n, r);
	}
	appendWebGLScene(e, t, n, r = W) {
		this.appendWebGLBloom(e, t, n, r);
	}
	appendWebGLBloom(e, t, n, r = W) {
		let i = r.shards, a = p(this.ageMs / this.lifetimeMs), o = this.size * H(i.sizeKeys, a) * t, s = V(i.alphaKeys, a) * n, c = J(i.colorKeys, a, i.hdrIntensity, i.startColor), l = Ri(this, i);
		e.addTriangle(this.x, this.y, o, this.rotation, c, s, l, Vi(i));
	}
	get dead() {
		return this.ageMs >= this.lifetimeMs;
	}
};
function Qa(e, t, n, r, i, a = W.shards, o = null, s = null) {
	let c = r === "click", l = (c ? a.clickRadius : a.trailRadius) * i, u = (c ? gt(a.clickSpeedMin, a.clickSpeedMax) : gt(a.trailSpeedMin, a.trailSpeedMax)) * i, d = c ? gt(a.clickLifetimeMinMs, a.clickLifetimeMaxMs) : gt(a.trailLifetimeMinMs, a.trailLifetimeMaxMs);
	return new Za({
		kind: r,
		x: e + Math.cos(n) * l,
		y: t + Math.sin(n) * l,
		velocityX: Math.cos(n) * u,
		velocityY: Math.sin(n) * u,
		rotation: 0,
		textureFrame: Math.random() < .5 ? 0 : 1,
		lifetimeMs: d,
		size: gt(a.sizeMin, a.sizeMax),
		lastUpdateTimeMs: o,
		ownerId: s
	});
}
//#endregion
//#region src/engine-input.js
var $a = class {
	_attachDomPointerListeners() {
		this.domPointerListenersAttached || (this.usesTouchInputFallback || (window.addEventListener("pointerdown", this._onPointerDown, { capture: !0 }), window.addEventListener("pointermove", this._onPointerMove, {
			capture: !0,
			passive: !0
		}), window.addEventListener("pointerup", this._onPointerUp, { capture: !0 }), window.addEventListener("pointercancel", this._onPointerCancel, { capture: !0 })), this.domPointerListenersAttached = !0, this._syncTouchActionListeners());
	}
	_attachTouchActionListeners() {
		if (this.touchActionListenersAttached) return;
		window.addEventListener("touchstart", this._onTouchStart, {
			capture: !0,
			passive: !1
		}), window.addEventListener("touchmove", this._onTouchMove, {
			capture: !0,
			passive: !1
		}), window.addEventListener("touchend", this._onTouchEnd, {
			capture: !0,
			passive: !0
		}), window.addEventListener("touchcancel", this._onTouchEnd, {
			capture: !0,
			passive: !0
		});
		let e = this._isHostInClosedShadowRoot();
		e && !this.usesTouchInputFallback && this.host.addEventListener("pointerdown", this._onClosedShadowPointerDown, { capture: !0 }), e && typeof this.host?.addEventListener == "function" && (this.host.addEventListener("touchstart", this._onTouchStart, {
			capture: !0,
			passive: !1
		}), this.host.addEventListener("touchmove", this._onTouchMove, {
			capture: !0,
			passive: !1
		}), this.host.addEventListener("touchend", this._onTouchEnd, {
			capture: !0,
			passive: !0
		}), this.host.addEventListener("touchcancel", this._onTouchEnd, {
			capture: !0,
			passive: !0
		}), this.closedShadowTouchListenersAttached = !0), this.touchActionListenersAttached = !0;
	}
	_detachTouchActionListeners() {
		if (!this.touchActionListenersAttached) {
			this.touchGestureStarts.clear(), this.touchPointerFilterResults.length = 0, this.closedShadowPointerDecisions = /* @__PURE__ */ new WeakMap(), this.closedShadowTouchListenersAttached = !1;
			return;
		}
		typeof window < "u" && (window.removeEventListener("touchstart", this._onTouchStart, !0), window.removeEventListener("touchmove", this._onTouchMove, !0), window.removeEventListener("touchend", this._onTouchEnd, !0), window.removeEventListener("touchcancel", this._onTouchEnd, !0)), this.closedShadowTouchListenersAttached && (this.host?.removeEventListener?.("touchstart", this._onTouchStart, !0), this.host?.removeEventListener?.("touchmove", this._onTouchMove, !0), this.host?.removeEventListener?.("touchend", this._onTouchEnd, !0), this.host?.removeEventListener?.("touchcancel", this._onTouchEnd, !0), this.closedShadowTouchListenersAttached = !1), this.host?.removeEventListener?.("pointerdown", this._onClosedShadowPointerDown, !0), this.touchGestureStarts.clear(), this.touchPointerFilterResults.length = 0, this.closedShadowPointerDecisions = /* @__PURE__ */ new WeakMap(), this.touchActionListenersAttached = !1;
	}
	_syncTouchActionListeners() {
		this.domPointerListenersAttached && (this.usesTouchInputFallback || d(this.config.touchAction).requiresShim) ? this._attachTouchActionListeners() : this._detachTouchActionListeners();
	}
	_detachDomPointerListeners() {
		this.domPointerListenersAttached && (this._detachTouchActionListeners(), typeof window < "u" && (this.usesTouchInputFallback || (window.removeEventListener("pointerdown", this._onPointerDown, !0), window.removeEventListener("pointermove", this._onPointerMove, !0)), window.removeEventListener("pointerup", this._onPointerUp, !0), window.removeEventListener("pointercancel", this._onPointerCancel, !0)), this.domPointerListenersAttached = !1);
	}
	_touchTargetsMatch(e, t, n) {
		if (!t || !n || t === n) return !0;
		let r = typeof e.composedPath == "function" ? e.composedPath() : [];
		return r.includes(t) && r.includes(n);
	}
	_touchInputsMatch(e, t, n, r, i) {
		let a = t.eventTarget && e.target && t.eventTarget === e.target;
		return Math.abs(t.clientX - n) <= 2 && Math.abs(t.clientY - r) <= 2 && (a || this._touchTargetsMatch(e, t.target, i));
	}
	_rememberTouchPointerFilterResult(e, t, n = t) {
		this.touchPointerFilterResults.push({
			accepted: t,
			clientX: e.clientX,
			clientY: e.clientY,
			createdAt: performance.now(),
			eventTarget: e.target,
			filterAccepted: n,
			target: e.target
		}), this.touchPointerFilterResults.length > 8 && this.touchPointerFilterResults.shift();
	}
	_consumeTouchPointerFilterResult(e, t) {
		let n = performance.now(), r = t.target ?? e.target;
		for (let i = this.touchPointerFilterResults.length - 1; i >= 0; i--) {
			let a = this.touchPointerFilterResults[i];
			if (n - a.createdAt > 1e3) {
				this.touchPointerFilterResults.splice(i, 1);
				continue;
			}
			if (this._touchInputsMatch(e, a, t.clientX, t.clientY, r)) return this.touchPointerFilterResults.splice(i, 1), a;
		}
	}
	_consumeTouchGestureState(e) {
		for (let t of this.touchGestureStarts.values()) if (!t.pointerDecisionConsumed && this._touchInputsMatch(e, t, e.clientX, e.clientY, e.target)) return t.pointerDecisionConsumed = !0, t;
		return null;
	}
	_isTouchEventInScope(e, t = null) {
		if (!this.host) return !0;
		let n = t ?? e.target;
		return n === this.host || n && typeof this.host.contains == "function" && this.host.contains(n) ? !0 : (typeof e.composedPath == "function" ? e.composedPath() : []).includes(this.host);
	}
	_isClosedShadowWindowTouchEvent(e) {
		return this._isHostInClosedShadowRoot() ? (e.currentTarget === void 0 || e.currentTarget === (typeof window < "u" ? window : null)) && !this._isTouchEventInScope(e, e.target) : !1;
	}
	_isHostInClosedShadowRoot() {
		let e = this.host;
		for (; typeof e?.getRootNode == "function";) {
			let t = e.getRootNode();
			if (!t?.host) return !1;
			if (t.mode === "closed") return !0;
			e = t.host;
		}
		return !1;
	}
	_handleClosedShadowPointerDown(e) {
		if (this.destroyed || this.paused || e.pointerType !== "touch") return;
		let t = !this.inputFilter || this.inputFilter(e);
		this.closedShadowPointerDecisions.set(e, t), this._handlePointerDown(e);
	}
	_createTouchPointerEvent(e, t, n = "pointermove", r = null) {
		let i = t.target ?? e.target, a = (e.touches ?? e.changedTouches)?.[0]?.identifier, o = r === null ? t.identifier === a : r === !0, s = Number.isFinite(t.pageX) ? t.pageX : t.clientX + (typeof window < "u" && window.pageXOffset || 0), c = Number.isFinite(t.pageY) ? t.pageY : t.clientY + (typeof window < "u" && window.pageYOffset || 0);
		return {
			type: n,
			target: i,
			currentTarget: e.currentTarget ?? (typeof window < "u" ? window : null),
			pointerId: t.identifier,
			pointerType: "touch",
			isPrimary: o,
			button: n === "pointermove" ? -1 : 0,
			buttons: n === "pointerup" || n === "pointercancel" ? 0 : 1,
			clientX: t.clientX,
			clientY: t.clientY,
			pageX: s,
			pageY: c,
			screenX: t.screenX ?? t.clientX,
			screenY: t.screenY ?? t.clientY,
			width: t.radiusX ? t.radiusX * 2 : 1,
			height: t.radiusY ? t.radiusY * 2 : 1,
			pressure: Number.isFinite(t.force) ? t.force : .5,
			timeStamp: e.timeStamp,
			cancelable: e.cancelable ?? !1,
			defaultPrevented: e.defaultPrevented ?? !1,
			composedPath: typeof e.composedPath == "function" ? e.composedPath.bind(e) : () => [],
			preventDefault: () => e.preventDefault?.(),
			stopPropagation: () => e.stopPropagation?.(),
			stopImmediatePropagation: () => e.stopImmediatePropagation?.()
		};
	}
	_acceptTouchStart(e, t, n = null) {
		let r = t.target ?? e.target, i = this._consumeTouchPointerFilterResult(e, t);
		if (!this._isTouchEventInScope(e, r)) return {
			accepted: !1,
			filterAccepted: !1,
			isPrimary: n,
			pointerDecisionConsumed: !1,
			pointerFilterPending: !1,
			target: r
		};
		if (i !== void 0) {
			let e = i.accepted;
			return {
				accepted: e,
				filterAccepted: i.filterAccepted ?? e,
				isPrimary: n,
				pointerDecisionConsumed: !0,
				pointerFilterPending: !1,
				target: r
			};
		}
		if (this.usesTouchInputFallback && this.inputFilter) {
			let i = this.inputFilter(this._createTouchPointerEvent(e, t, "pointerdown", n));
			return {
				accepted: i,
				filterAccepted: i,
				isPrimary: n,
				pointerDecisionConsumed: !0,
				pointerFilterPending: !1,
				target: r
			};
		}
		return this.inputFilter ? {
			accepted: !1,
			filterAccepted: !1,
			isPrimary: n,
			pointerDecisionConsumed: !1,
			pointerFilterPending: !0,
			target: r
		} : {
			accepted: !0,
			filterAccepted: !0,
			isPrimary: n,
			pointerDecisionConsumed: !1,
			pointerFilterPending: !1,
			target: r
		};
	}
	_handleTouchStart(e) {
		if (this.destroyed || this.paused || this._isClosedShadowWindowTouchEvent(e)) return;
		let t = e.changedTouches, n = d(this.config.touchAction), r = (e.touches ?? t)?.[0]?.identifier;
		for (let i = 0; i < (t?.length ?? 0); i++) {
			let a = t[i], o = a.identifier === r, s = this._acceptTouchStart(e, a, o);
			if (this.touchGestureStarts.set(a.identifier, {
				...s,
				clientX: a.clientX,
				clientY: a.clientY,
				eventTarget: e.target,
				filterAccepted: s.filterAccepted ?? s.accepted,
				isPrimary: o,
				policy: n,
				preventDefault: null,
				x: a.clientX,
				y: a.clientY
			}), this.usesTouchInputFallback && s.filterAccepted) {
				let t = this._startDomPointer(this._createTouchPointerEvent(e, a, "pointerdown", o)), n = this.touchGestureStarts.get(a.identifier);
				n && (n.accepted = t, n.pointerFilterPending = !1, t && (this.fallbackTouchPointerId = a.identifier));
			}
		}
		n.blockAll && e.cancelable && Array.from(this.touchGestureStarts.values()).some((e) => e.accepted) && e.preventDefault();
	}
	_getAcceptedTouchCount(e) {
		let t = e.touches ?? e.changedTouches, n = 0;
		for (let e = 0; e < (t?.length ?? 0); e++) this.touchGestureStarts.get(t[e].identifier)?.filterAccepted && n++;
		return n;
	}
	_isTouchDirectionAllowed(e, t, n) {
		return t === "x" ? e.allowX ? e.xDirections.has(n < 0 ? c.negative : c.positive) : !1 : e.allowY ? e.yDirections.has(n < 0 ? c.negative : c.positive) : !1;
	}
	_shouldPreventTouchMove(e, t, n) {
		let r = e.policy;
		if (r.blockAll) return !0;
		if (n > 1) return !r.allowPinch;
		if (e.preventDefault !== null) return e.preventDefault;
		let i = t.clientX - e.x, a = t.clientY - e.y, o = Math.abs(i), s = Math.abs(a);
		if (Math.max(o, s) < 2) return !1;
		if (!r.allowX && !r.allowY) return e.preventDefault = !0, !0;
		if (o === s) return !1;
		let c = o > s ? "x" : "y", l = c === "x" ? i : a;
		return e.preventDefault = !this._isTouchDirectionAllowed(r, c, l), e.preventDefault;
	}
	_handleTouchMove(e) {
		if (this.destroyed || this.paused || this._isClosedShadowWindowTouchEvent(e)) return;
		let t = e.changedTouches, n = !1;
		if (e.cancelable) {
			let r = this._getAcceptedTouchCount(e);
			for (let e = 0; e < (t?.length ?? 0); e++) {
				let i = t[e], a = this.touchGestureStarts.get(i.identifier);
				if (a?.accepted && (n = this._shouldPreventTouchMove(a, i, r), n)) break;
			}
		}
		if (this.usesTouchInputFallback) {
			let n = performance.now(), r = this._getTrailInputTime(n), i = this._getDomInputSourceTime(e.timeStamp, n), a = this._getDomTrailSampleTime(i, n, r);
			for (let n = 0; n < (t?.length ?? 0); n++) {
				let r = t[n], o = this.touchGestureStarts.get(r.identifier);
				o?.accepted && this._pointerMoveAtTime(this._getDomPointerInput(this._createTouchPointerEvent(e, r, "pointermove", o.isPrimary)), a, i);
			}
		}
		n && e.cancelable && e.preventDefault();
	}
	_handleTouchEnd(e) {
		if (this._isClosedShadowWindowTouchEvent(e)) return;
		let t = e.changedTouches, n = e.type === "touchcancel" ? "pointercancel" : "pointerup";
		for (let r = 0; r < (t?.length ?? 0); r++) {
			let i = t[r], a = this.touchGestureStarts.get(i.identifier);
			if (this.usesTouchInputFallback && a?.accepted) {
				let t = this._createTouchPointerEvent(e, i, n, a.isPrimary);
				n === "pointercancel" ? this.pointerCancel(t.pointerId) : this.pointerUp(t.pointerId), this.fallbackTouchPointerId === t.pointerId && (this.fallbackTouchPointerId = null);
			}
			this.touchGestureStarts.delete(i.identifier);
		}
		if (e.touches?.length === 0) {
			let e = this.fallbackTouchPointerId;
			this.usesTouchInputFallback && e !== null && this.activePointerId === e && this.activePointerSource === "press" && (n === "pointercancel" ? this.pointerCancel(e) : this.pointerUp(e)), this.fallbackTouchPointerId = null, this.touchGestureStarts.clear(), this.touchPointerFilterResults.length = 0;
		}
	}
	_getCanvasRect() {
		if (typeof this.canvas?.getBoundingClientRect == "function") {
			let e = this.canvas.getBoundingClientRect(), t = this.canvas.ownerDocument?.defaultView;
			if (typeof t?.getComputedStyle != "function") return e;
			let n = t.getComputedStyle(this.canvas), r = (parseFloat(n.borderLeftWidth) || 0) + (parseFloat(n.paddingLeft) || 0), i = (parseFloat(n.borderRightWidth) || 0) + (parseFloat(n.paddingRight) || 0), a = (parseFloat(n.borderTopWidth) || 0) + (parseFloat(n.paddingTop) || 0), o = (parseFloat(n.borderBottomWidth) || 0) + (parseFloat(n.paddingBottom) || 0), s = n.boxSizing === "border-box", c = parseFloat(n.width) + (s ? 0 : r + i), l = parseFloat(n.height) + (s ? 0 : a + o);
			if (!(c > 0 && l > 0)) return e;
			let u = e.width / c, d = e.height / l;
			return {
				left: e.left + r * u,
				top: e.top + a * d,
				width: Math.max(0, c - r - i) * u,
				height: Math.max(0, l - a - o) * d
			};
		}
		return this.host && !v(this.host) && typeof this.host.getBoundingClientRect == "function" ? this.host.getBoundingClientRect() : {
			left: 0,
			top: 0,
			width: this.width || this.canvas?.width || 0,
			height: this.height || this.canvas?.height || 0
		};
	}
	_getPointerPosition(e, t = this._getCanvasRect()) {
		let n = t.width > 0 ? this.width / t.width : 1, r = t.height > 0 ? this.height / t.height : 1;
		return {
			x: f((e.clientX - t.left) * n, 0, this.width),
			y: f((e.clientY - t.top) * r, 0, this.height)
		};
	}
	_normalizePointerInput(e) {
		return !e || !Number.isFinite(e.x) || !Number.isFinite(e.y) || e.pointerId !== void 0 && !Number.isFinite(e.pointerId) || e.pointerType !== void 0 && e.pointerType !== "mouse" && e.pointerType !== "touch" && e.pointerType !== "pen" ? null : {
			x: f(e.x, 0, this.width),
			y: f(e.y, 0, this.height),
			pointerId: e.pointerId ?? 1,
			pointerType: e.pointerType ?? "mouse"
		};
	}
	_getDomPointerInput(e, t = e, n) {
		let r = this._getPointerPosition(e, n), i = e.pointerType || t.pointerType || "mouse";
		return {
			...r,
			pointerId: e.pointerId ?? t.pointerId ?? 1,
			pointerType: i
		};
	}
	_getDomInputSourceTime(e, t) {
		if (!Number.isFinite(e) || e <= 0) return t;
		let n = e;
		return n > t + 1e3 && Number.isFinite(performance.timeOrigin) && (n -= performance.timeOrigin), n < 0 || n > t + 1e3 ? t : Math.min(n, t);
	}
	_getDomTrailSampleTime(e, t, n) {
		let r = Math.max(0, t - e);
		return Math.max(0, n - m(r, this.config.trailTimeScale));
	}
	_getTrailInputTime(e = performance.now()) {
		return this._advanceTrailTime(e), this.trailTimeMs;
	}
	_getClickInputTime(e = performance.now()) {
		return this._advanceClickTime(e), this.clickTimeMs;
	}
	_advanceClickTime(e = performance.now()) {
		if (this.paused || !Number.isFinite(e)) return 0;
		if (this.lastClickTimeSource === null) return this.lastClickTimeSource = e, 0;
		let t = e - this.lastClickTimeSource;
		if (t <= 0) return 0;
		let n = m(t, this.config.clickTimeScale);
		return this.clickTimeMs += n, this.lastClickTimeSource = e, n;
	}
	_advanceTrailTime(e = performance.now()) {
		if (this.paused || !Number.isFinite(e)) return 0;
		if (this.lastTrailTimeSource === null) return this.lastTrailTimeSource = e, 0;
		let t = e - this.lastTrailTimeSource;
		if (t <= 0) return 0;
		let n = m(t, this.config.trailTimeScale);
		return this.trailTimeMs += n, this.lastTrailTimeSource = e, n;
	}
	_getPointerDownDecision(e) {
		let t = {
			accepted: !1,
			rememberTouchPointerFilterResult: !1,
			touchState: null
		}, n = e.pointerType || "mouse", r = n === "touch" && e.type === "pointerdown" && this.touchActionListenersAttached, i = r && this.closedShadowPointerDecisions.has(e), a = i ? this.closedShadowPointerDecisions.get(e) : void 0, o = r && this._isHostInClosedShadowRoot() && !this._isTouchEventInScope(e, e.target);
		if (i && this.closedShadowPointerDecisions.delete(e), r) {
			let n = o ? null : this._consumeTouchGestureState(e);
			if (t.touchState = n, n && !n.pointerFilterPending) return t.accepted = n.accepted, t;
			if (n) return t.accepted = i ? a : !this.inputFilter || this.inputFilter(e), n.accepted = t.accepted, n.filterAccepted = t.accepted, n.pointerFilterPending = !1, t;
		}
		if (i) return t.accepted = a, t.rememberTouchPointerFilterResult = r, t;
		if (n === "mouse" && e.button > 0) return t;
		if (!r && this.host) {
			let n = this._getCanvasRect();
			if (!(n.width > 0 && n.height > 0 && e.clientX >= n.left && e.clientX <= n.left + n.width && e.clientY >= n.top && e.clientY <= n.top + n.height)) return t;
		}
		return r && !this._isTouchEventInScope(e, e.target) ? (t.rememberTouchPointerFilterResult = !this._isHostInClosedShadowRoot(), t) : (t.accepted = !this.inputFilter || this.inputFilter(e), t.rememberTouchPointerFilterResult = r, t);
	}
	_startDomPointer(e) {
		let t = this.pointerDown(this._getDomPointerInput(e));
		return t && this.config.inputSamplingRate > 0 && (this.lastInputSampleSourceTime = this._getDomInputSourceTime(e.timeStamp, performance.now())), t;
	}
	_handlePointerDown(e) {
		if (this.destroyed || this.paused) return;
		let t = this._getPointerDownDecision(e);
		if (!t.accepted) {
			t.touchState && (t.touchState.accepted = !1, t.touchState.filterAccepted = !1, t.touchState.pointerFilterPending = !1), t.rememberTouchPointerFilterResult && this._rememberTouchPointerFilterResult(e, !1, !1);
			return;
		}
		let n = this._startDomPointer(e) && t.accepted;
		t.touchState && (t.touchState.accepted = n, t.touchState.filterAccepted = t.accepted, t.touchState.pointerFilterPending = !1), t.rememberTouchPointerFilterResult && this._rememberTouchPointerFilterResult(e, n, t.accepted);
	}
	pointerDown(e) {
		if (this.destroyed || this.paused) return !1;
		let t = this._normalizePointerInput(e);
		if (!t || this.activePointerId !== null && this.activePointerSource !== "hover") return !1;
		this.activePointerSource === "hover" && this._releaseActivePointer(!1), this.activePointerId = t.pointerId, this.activePointerSource = "press", this._beginTrailOwner();
		let n = performance.now();
		return this.lastPointerPosition = {
			x: t.x,
			y: t.y
		}, this.lastPointerTime = this._getTrailInputTime(n), this.lastInputSampleSourceTime = n, this.trailDistanceSinceShard = 0, this.config.trailEnabled && this._startTrailStroke(this.lastPointerPosition, this.lastPointerTime), this.config.clickEnabled && this._spawnClick(t.x, t.y), this._requestRender(), !0;
	}
	_handlePointerMove(e) {
		if (this.destroyed || this.paused || !this.config.trailEnabled || this.activePointerId === null && !this.config.trailAlways || this.activePointerId === null && this.config.trailAlways && !this._getPointerDownDecision(e).accepted) return;
		let t = typeof e.getCoalescedEvents == "function" ? e.getCoalescedEvents() : [e], n = t.length > 0 ? t : [e], r = performance.now(), i = this._getTrailInputTime(r), a;
		for (let t of n) {
			let n = t.pointerId ?? e.pointerId ?? 1, o = t.pointerType || e.pointerType || "mouse";
			if (!Number.isFinite(t.clientX) || !Number.isFinite(t.clientY) || !Number.isFinite(n) || o !== "mouse" && o !== "touch" && o !== "pen" || this.activePointerId !== null && n !== this.activePointerId) continue;
			let s = this._getDomInputSourceTime(t.timeStamp ?? e.timeStamp, r);
			if (this.activePointerId !== null && !this._isInputSampleDue(s)) continue;
			let c = this._getDomTrailSampleTime(s, r, i);
			a ?? (a = this._getCanvasRect()), this._pointerMoveAtTime(this._getDomPointerInput(t, e, a), c, s);
		}
	}
	pointerMove(e) {
		let t = performance.now();
		return this._pointerMoveAtTime(e, this._getTrailInputTime(t), t);
	}
	_pointerMoveAtTime(e, t = null, n = null) {
		if (this.destroyed || this.paused || !this.config.trailEnabled) return !1;
		let r = this._normalizePointerInput(e);
		if (!r) return !1;
		let i = {
			x: r.x,
			y: r.y
		}, a = Number.isFinite(t) ? t : this._getTrailInputTime(), o = Number.isFinite(n) ? n : performance.now(), s = Math.max(this.lastPointerTime, a);
		return this.activePointerId === null && this.config.trailAlways ? (this.activePointerId = r.pointerId, this.activePointerSource = "hover", this._beginTrailOwner(), this.lastPointerPosition = i, this.lastPointerTime = s, this.lastInputSampleSourceTime = o, this.trailDistanceSinceShard = 0, this._startTrailStroke(i, s, !0), this._requestRender(), !0) : this.activePointerId === null || r.pointerId !== this.activePointerId ? !1 : !this._acceptInputSample(o) || (this._ensureCurrentTrailStroke(s), this._appendPointerSample(i, s), this._requestRender(), !0);
	}
	_isInputSampleDue(e) {
		let t = this.config.inputSamplingRate;
		return t <= 0 || !Number.isFinite(this.lastInputSampleSourceTime) || e - this.lastInputSampleSourceTime >= 1e3 / t;
	}
	_acceptInputSample(e) {
		return this._isInputSampleDue(e) ? (this.config.inputSamplingRate > 0 && (this.lastInputSampleSourceTime = e), !0) : !1;
	}
	_startTrailStroke(e, t, n = !1) {
		let r = [x(e.x, e.y, t)];
		if (n) {
			let n = e.x < this.width ? e.x + .5 : e.x - .5;
			r.push(x(n, e.y, t));
		}
		this.currentTrailStroke = {
			active: !0,
			ownerId: this.activeTrailOwnerId,
			points: r,
			pointsVersion: 0
		}, this.trailStrokes.push(this.currentTrailStroke);
	}
	_beginTrailOwner() {
		let e = this.nextTrailOwnerId;
		this.nextTrailOwnerId++, this.activeTrailOwnerId = e, this.trailShardCounts.set(e, 0);
	}
	_releaseTrailShardOwner(e) {
		if (e.kind !== "trail" || !Number.isFinite(e.ownerId)) return;
		let t = Math.max(0, (this.trailShardCounts.get(e.ownerId) ?? 0) - 1);
		if (t === 0 && e.ownerId !== this.activeTrailOwnerId) {
			this.trailShardCounts.delete(e.ownerId);
			return;
		}
		this.trailShardCounts.set(e.ownerId, t);
	}
	_ensureCurrentTrailStroke(e) {
		this.lastPointerPosition && (this.currentTrailStroke ? (this.currentTrailStroke.points.length === 0 || this.currentTrailStroke.points.length === 1 && e - this.currentTrailStroke.points[0].bornAt >= this.fxConfig.trail.lifetimeMs) && (this.currentTrailStroke.points.length = 0, this.currentTrailStroke.points.push(x(this.lastPointerPosition.x, this.lastPointerPosition.y, e)), S(this.currentTrailStroke), this.lastPointerTime = e, this.trailDistanceSinceShard = 0) : (this._startTrailStroke(this.lastPointerPosition, e), this.lastPointerTime = e, this.trailDistanceSinceShard = 0));
	}
	_appendPointerSample(e, t) {
		if (this._invalidateCanvasBoundsScope(), !this.currentTrailStroke || !this.lastPointerPosition) return;
		let n = this.lastPointerPosition, r = g(n, e), i = this._getScale(), a = Math.max(.5, this.fxConfig.trail.minVertexDistance * i);
		if (r < a) return;
		let o = Math.min(512, Math.floor(r / a)), s = this.currentTrailStroke.points, c = s.length === 1 ? t : this.lastPointerTime;
		s.length === 1 && (s[0].bornAt = t);
		for (let r = 1; r <= o; r++) {
			let i = r / o, a = h(n.x, e.x, i), s = h(n.y, e.y, i), l = h(c, t, i);
			this.currentTrailStroke.points.push(x(a, s, l));
		}
		S(this.currentTrailStroke), this._spawnTrailShards(n, e, i, this.lastPointerTime, t), this.lastPointerPosition = e, this.lastPointerTime = t;
	}
	_handlePointerUp(e) {
		this.pointerUp(e.pointerId ?? 1);
	}
	_handlePointerCancel(e) {
		this.pointerCancel(e.pointerId ?? 1);
	}
	pointerUp(e = 1) {
		return this.destroyed || this.paused || !Number.isFinite(e) || this.activePointerId === null || e !== this.activePointerId ? !1 : (this._releaseActivePointer(!1), !0);
	}
	pointerCancel(e = 1) {
		return this.destroyed || this.paused || !Number.isFinite(e) || this.activePointerId === null || e !== this.activePointerId ? !1 : (this._releaseActivePointer(!0), !0);
	}
	_cancelPointer() {
		this.touchGestureStarts.clear(), this.touchPointerFilterResults.length = 0, this.closedShadowPointerDecisions = /* @__PURE__ */ new WeakMap(), this.activePointerId !== null && this._releaseActivePointer(!0);
	}
	_releaseActivePointer(e = !1) {
		let t = this.activePointerId, n = this.activeTrailOwnerId;
		if (this.currentTrailStroke && (this.currentTrailStroke.active = !1, e || this.currentTrailStroke.points.length < 2)) {
			S(this.currentTrailStroke);
			let e = this.trailStrokes.indexOf(this.currentTrailStroke);
			e >= 0 && this.trailStrokes.splice(e, 1);
		}
		this.currentTrailStroke = null, this.activeTrailOwnerId = null, n !== null && (this.trailShardCounts.get(n) ?? 0) === 0 && this.trailShardCounts.delete(n), this.fallbackTouchPointerId === t && (this.fallbackTouchPointerId = null), this.activePointerId = null, this.activePointerSource = null, this.lastPointerPosition = null, this.lastPointerTime = 0, this.lastInputSampleSourceTime = null, this.trailDistanceSinceShard = 0, this._requestRender();
	}
}, X = 3, eo = 4, to = 64, no = 16, ro = 7;
function Z(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
function io(e) {
	return Z(e, 0, 1);
}
function ao(e, t, n) {
	let r = io((n - e) / (t - e));
	return r * r * (3 - 2 * r);
}
function oo(e, t, n, r) {
	let i = Z(n, .1, .75), a = Math.max(1, Math.floor(e * i), Math.floor(t * i)), o = Math.log2(a) + Math.min(Math.max(0, r), 10) - 10;
	return {
		levelCount: Z(Math.floor(o), 1, no),
		sampleScale: .5 + o - Math.floor(o)
	};
}
function so(e, t, n, r, i, a, o) {
	let s = Math.max(e, t, n);
	if (s <= 0) return r[i] = 0, r[i + 1] = 0, r[i + 2] = 0, 0;
	let c = tr(s, a, o), l = c / Math.max(s, 1e-4);
	return r[i] = Math.max(0, e * l), r[i + 1] = Math.max(0, t * l), r[i + 2] = Math.max(0, n * l), c;
}
function co(e, t, n, r = 0, i = 0, a = r, o = 0, s = 0) {
	let c = Math.max(1, n) / 65025, l = r > 0 && i > 0, u = l ? r : e.length / eo, d = l ? i : 1, f = l ? a : u, p = f, m = l ? s + i : 1, h = -1, g = -1, _ = 0;
	t.fill(0);
	for (let n = 0; n < d; n++) {
		let r = l ? ((s + n) * f + o) * X : 0;
		for (let i = 0; i < u; i++) {
			let a = e[_ + 3], u = e[_] !== 0 || e[_ + 1] !== 0 || e[_ + 2] !== 0;
			if (a !== 0 && u && (t[r] = e[_] * a * c, t[r + 1] = e[_ + 1] * a * c, t[r + 2] = e[_ + 2] * a * c, l)) {
				let e = o + i, t = s + n;
				p = Math.min(p, e), m = Math.min(m, t), h = Math.max(h, e), g = Math.max(g, t);
			}
			_ += eo, r += X;
		}
	}
	return h < p || g < m ? null : {
		minimumX: p,
		minimumY: m,
		maximumX: h,
		maximumY: g
	};
}
function lo(e, t, n = 0, r = 0, i = n, a = 0, o = 0) {
	let s = n > 0 && r > 0, c = s ? n : e.length / eo, l = s ? r : 1, u = s ? i : c, d = u, f = s ? o + r : 1, p = -1, m = -1, h = 0;
	t.fill(0);
	for (let n = 0; n < l; n++) {
		let r = s ? (o + n) * u + a : 0;
		for (let i = 0; i < c; i++) {
			let c = e[h + 3] / 255;
			if (c > 0 && (t[r] = c, s)) {
				let e = a + i, t = o + n;
				d = Math.min(d, e), f = Math.min(f, t), p = Math.max(p, e), m = Math.max(m, t);
			}
			h += eo, r++;
		}
	}
	return p < d || m < f ? null : {
		minimumX: d,
		minimumY: f,
		maximumX: p,
		maximumY: m
	};
}
function uo(e, t, n, r, i, a, o, s) {
	let c = Z(r, 0, t - 1), l = Z(i, 0, n - 1), u = Math.floor(c), d = Math.floor(l);
	fo(e, t, u, Math.min(u + 1, t - 1), d, Math.min(d + 1, n - 1), c - u, l - d, a, o, s);
}
function fo(e, t, n, r, i, a, o, s, c, l, u) {
	let d = (1 - o) * (1 - s) * c, f = o * (1 - s) * c, p = (1 - o) * s * c, m = o * s * c, h = (i * t + n) * X, g = (i * t + r) * X, _ = (a * t + n) * X, v = (a * t + r) * X;
	for (let t = 0; t < X; t++) l[u + t] += e[h + t] * d + e[g + t] * f + e[_ + t] * p + e[v + t] * m;
}
function po(e, t, n, r, i) {
	let a = Z(r, 0, t - 1), o = Z(i, 0, n - 1), s = Math.floor(a), c = Math.floor(o);
	return mo(e, t, s, Math.min(s + 1, t - 1), c, Math.min(c + 1, n - 1), a - s, o - c);
}
function mo(e, t, n, r, i, a, o, s) {
	return e[i * t + n] * (1 - o) * (1 - s) + e[i * t + r] * o * (1 - s) + e[a * t + n] * (1 - o) * s + e[a * t + r] * o * s;
}
function ho(e, t, n, r, i, a, o, s, c = null, l = 0, u = 0) {
	if (c) {
		let n = l * 6, r = u * 6;
		yo(e, t, c.x, n, c.y, r, o, s), yo(e, t, c.x, n, c.y, r + 3, o, s), yo(e, t, c.x, n + 3, c.y, r, o, s), yo(e, t, c.x, n + 3, c.y, r + 3, o, s);
		return;
	}
	let d = r + -a, f = r + a, p = i + -a, m = i + a;
	uo(e, t, n, d, p, .25, o, s), uo(e, t, n, d, m, .25, o, s), uo(e, t, n, f, p, .25, o, s), uo(e, t, n, f, m, .25, o, s);
}
function go(e, t, n, r, i, a, o = null, s = 0, c = 0) {
	if (o) {
		let n = s * 6, r = c * 6, i = 0;
		return i += bo(e, t, o.x, n, o.y, r) * .25, i += bo(e, t, o.x, n, o.y, r + 3) * .25, i += bo(e, t, o.x, n + 3, o.y, r) * .25, i += bo(e, t, o.x, n + 3, o.y, r + 3) * .25, i;
	}
	let l = r + -a, u = r + a, d = i + -a, f = i + a, p = 0;
	return p += po(e, t, n, l, d) * .25, p += po(e, t, n, l, f) * .25, p += po(e, t, n, u, d) * .25, p += po(e, t, n, u, f) * .25, p;
}
function _o(e, t, n) {
	let r = new Float64Array(t * 6), i = e / t;
	for (let a = 0; a < t; a++) {
		let t = (a + .5) * i - .5;
		for (let i = 0; i < 2; i++) {
			let o = Z(t + (i === 0 ? -n : n), 0, e - 1), s = Math.floor(o), c = a * 6 + i * 3;
			r[c] = s, r[c + 1] = Math.min(s + 1, e - 1), r[c + 2] = o - s;
		}
	}
	return r;
}
function vo(e, t, n, r, i) {
	return {
		sourceWidth: e,
		sourceHeight: t,
		outputWidth: n,
		outputHeight: r,
		offset: i,
		x: _o(e, n, i),
		y: _o(t, r, i)
	};
}
function yo(e, t, n, r, i, a, o, s) {
	fo(e, t, n[r], n[r + 1], i[a], i[a + 1], n[r + 2], i[a + 2], .25, o, s);
}
function bo(e, t, n, r, i, a) {
	return mo(e, t, n[r], n[r + 1], i[a], i[a + 1], n[r + 2], i[a + 2]);
}
function xo(e, t) {
	return e === t || e.buffer !== void 0 && e.buffer === t.buffer && e.byteOffset < t.byteOffset + t.byteLength && t.byteOffset < e.byteOffset + e.byteLength;
}
function So(e, t, n, r, i, a = null) {
	return Number.isInteger(t) && t > 0 && Number.isInteger(n) && n > 0 && e.length === t * n * r && !xo(e, i) && (!a || !xo(e, a));
}
function Co(e, t, n, r, i, a, o, s = null, c = !1, l = null) {
	let u = t / i, d = n / a, f = 0, p = 0, m = i, h = a;
	(s || !So(r, i, a, 1, e)) && r.fill(0), s && (f = Z(Math.floor((s.minimumX - 2) / u) - 1, 0, i), p = Z(Math.floor((s.minimumY - 2) / d) - 1, 0, a), m = Z(Math.ceil((s.maximumX + 3) / u) + 1, 0, i), h = Z(Math.ceil((s.maximumY + 3) / d) + 1, 0, a));
	for (let a = p; a < h; a++) {
		let s = l ? 0 : (a + .5) * d - .5;
		for (let d = f; d < m; d++) {
			let f = go(e, t, n, l ? 0 : (d + .5) * u - .5, s, o, l, d, a);
			r[a * i + d] = c ? io(f) : Math.max(0, f);
		}
	}
}
function wo(e, t, n, r, i, a, o, s = null, c = null) {
	Co(e, t, n, r, i, a, o, s, !0, c);
}
function To(e, t, n, r, i, a, o, s, c = null) {
	let l = i / t, u = a / n, d = Math.max(0, s) * .5;
	So(o, t, n, 1, e, r) || o.fill(0);
	for (let s = 0; s < n; s++) {
		let n = c ? 0 : (s + .5) * u - .5;
		for (let u = 0; u < t; u++) {
			let f = go(r, i, a, c ? 0 : (u + .5) * l - .5, n, d, c, u, s), p = s * t + u;
			o[p] = Math.max(0, e[p] + f);
		}
	}
}
function Eo(e, t, n, r, i, a, o, s, c = T, l = !0, u = n / t, d = null, f = null, p = null) {
	let m = t / i, h = n / a, g = 0, _ = 0, v = i, y = a, b = i, x = a, S = -1, C = -1;
	r.fill(0), f?.fill(0), d && (g = Z(Math.floor((d.minimumX - 2) / m) - 1, 0, i), _ = Z(Math.floor((d.minimumY - 2) / h) - 1, 0, a), v = Z(Math.ceil((d.maximumX + 3) / m) + 1, 0, i), y = Z(Math.ceil((d.maximumY + 3) / h) + 1, 0, a));
	for (let a = _; a < y; a++) {
		let l = p ? 0 : (a + .5) * h - .5;
		for (let u = g; u < v; u++) {
			let d = p ? 0 : (u + .5) * m - .5, h = (a * i + u) * X;
			r[h] = 0, r[h + 1] = 0, r[h + 2] = 0, ho(e, t, n, d, l, 1, r, h, p, u, a);
			let g = so(Math.min(c, r[h]), Math.min(c, r[h + 1]), Math.min(c, r[h + 2]), r, h, o, s), _ = a * i + u;
			f && (f[_] = g), g > 0 && (b = Math.min(b, u), x = Math.min(x, a), S = Math.max(S, u), C = Math.max(C, a));
		}
	}
	return S < b || C < x ? null : {
		minimumX: b,
		minimumY: x,
		maximumX: S,
		maximumY: C
	};
}
function Do(e, t, n, r, i, a, o = null) {
	let s = t / i, c = n / a, l = i, u = a, d = -1, f = -1;
	r.fill(0);
	for (let p = 0; p < a; p++) {
		let a = o ? 0 : (p + .5) * c - .5;
		for (let c = 0; c < i; c++) {
			let m = o ? 0 : (c + .5) * s - .5, h = (p * i + c) * X;
			ho(e, t, n, m, a, 1, r, h, o, c, p), Math.max(r[h], r[h + 1], r[h + 2]) > 0 && (l = Math.min(l, c), u = Math.min(u, p), d = Math.max(d, c), f = Math.max(f, p));
		}
	}
	return d < l || f < u ? null : {
		minimumX: l,
		minimumY: u,
		maximumX: d,
		maximumY: f
	};
}
function Oo(e, t, n, r, i, a, o, s, c = null) {
	let l = i / t, u = a / n, d = Math.max(0, s) * .5;
	So(o, t, n, X, e, r) || o.fill(0);
	for (let s = 0; s < n; s++) {
		let n = c ? 0 : (s + .5) * u - .5;
		for (let u = 0; u < t; u++) {
			let f = c ? 0 : (u + .5) * l - .5, p = (s * t + u) * X;
			o[p] = e[p], o[p + 1] = e[p + 1], o[p + 2] = e[p + 2], ho(r, i, a, f, n, d, o, p, c, u, s);
		}
	}
	return {
		minimumX: 0,
		minimumY: 0,
		maximumX: t - 1,
		maximumY: n - 1
	};
}
function ko(e, t, n, r = e.length / X, i = null, a = null, o = null) {
	let s = D(n), c = o?.outputCompositing === "browser-overlay", l = c && K(o?.hostCompositing), u = c && !l && o?.overlayColorCompensation === "bright-core", d = c ? o?.coverage : null, f = c ? o?.sceneCoverage : null, p = io(o?.opacity ?? 1), m = io(o?.overlayAlphaLimit ?? 1), h = o?.deferOverlayAlphaLimit === !0, g = Math.max(1, Math.floor(r)), _ = Math.ceil(e.length / (g * X)), v = i ? Z(Math.floor(i.minimumX), 0, g) : 0, y = i ? Z(Math.floor(i.minimumY), 0, _) : 0, b = i ? Z(Math.ceil(i.maximumX + 1), v, g) : g, x = i ? Z(Math.ceil(i.maximumY + 1), y, _) : _, S = Math.max(1, a?.feather ?? 1), C = a?.left, w = a?.right, T = a?.top, E = a?.bottom;
	for (let n = y; n < x; n++) {
		let r = (n * g + v) * X, i = (n * g + v) * eo, o = T ? jo(n - a.minimumY, S) : 0, _ = E ? jo(a.maximumY - n, S) : 0, y = Math.max((T?.[0] ?? 0) * o, (E?.[0] ?? 0) * _), x = Math.max((T?.[1] ?? 0) * o, (E?.[1] ?? 0) * _), D = Math.max((T?.[2] ?? 0) * o, (E?.[2] ?? 0) * _);
		for (let o = v; o < b; o++) {
			let _ = C ? jo(o - a.minimumX, S) : 0, v = w ? jo(a.maximumX - o, S) : 0, b = Math.max(y, (C?.[0] ?? 0) * _, (w?.[0] ?? 0) * v), T = Math.max(x, (C?.[1] ?? 0) * _, (w?.[1] ?? 0) * v), E = Math.max(D, (C?.[2] ?? 0) * _, (w?.[2] ?? 0) * v), O = A(Math.max(0, e[r] - b) * s), k = A(Math.max(0, e[r + 1] - T) * s), j = A(Math.max(0, e[r + 2] - E) * s), M = Math.max(O, k, j), N = n * g + o, P = M, F = M;
			if (c) {
				if (F = A(Math.max(0, d?.[N] ?? 0) * s), l) P = Math.max(M, Math.min(1, F));
				else if (h) P = F;
				else {
					let e = io(f?.[N] ?? 0), t = Math.max(0, m - e);
					P = Math.min(F, t);
				}
			}
			if (P <= 1e-5 || !c && M <= 1e-5) t[i] = 0, t[i + 1] = 0, t[i + 2] = 0, t[i + 3] = 0;
			else {
				let n = c && !l ? h ? P : Math.max(P, F) : P, a = io(O / n), o = io(k / n), f = io(j / n);
				if (u) {
					let t = Math.max(p, 1e-6), n = A(Math.max(0, d?.[N] ?? 0) * s / t), i = ao(.25, .75, A(Math.max(e[r], e[r + 1], e[r + 2]) * s / t) / Math.max(n, 1e-6)), c = ao(.03125, .25, n), l = Math.max(a, o, f), u = ee * i * c;
					a += (l - a) * u, o += (l - o) * u, f += (l - f) * u;
				}
				t[i] = Math.round(a * 255), t[i + 1] = Math.round(o * 255), t[i + 2] = Math.round(f * 255), t[i + 3] = Math.round(P * 255);
			}
			r += X, i += eo;
		}
	}
}
function Ao(e, t, n, r, i, a = null) {
	let o = Math.max(0, i) * .5;
	r.fill(0);
	for (let i = 0; i < n; i++) for (let s = 0; s < t; s++) {
		let c = (i * t + s) * X;
		ho(e, t, n, s, i, o, r, c, a, s, i);
	}
}
function jo(e, t) {
	let n = io(1 - Math.max(0, e) / t);
	return n * n * (3 - 2 * n);
}
function Mo(e, t, n, r, i) {
	if (!r || !i.left && !i.right && !i.top && !i.bottom) return null;
	let a = Z(Math.floor(r.minimumX), 0, t - 1), o = Z(Math.floor(r.minimumY), 0, n - 1), s = Z(Math.ceil(r.maximumX), a, t - 1), c = Z(Math.ceil(r.maximumY), o, n - 1), l = (n) => {
		let r = [
			0,
			0,
			0
		];
		return n((n, i) => {
			let a = (i * t + n) * X;
			for (let t = 0; t < X; t++) r[t] = Math.max(r[t], e[a + t]);
		}), r;
	}, u = {
		minimumX: a,
		minimumY: o,
		maximumX: s,
		maximumY: c,
		feather: Z(Math.round(Math.min(s - a + 1, c - o + 1) * .125), 2, 16),
		left: null,
		right: null,
		top: null,
		bottom: null
	};
	return i.top && (u.top = l((e) => {
		for (let t = a; t <= s; t++) e(t, o);
	})), i.bottom && (u.bottom = l((e) => {
		for (let t = a; t <= s; t++) e(t, c);
	})), i.left && (u.left = l((e) => {
		for (let t = o; t <= c; t++) e(a, t);
	})), i.right && (u.right = l((e) => {
		for (let t = o; t <= c; t++) e(s, t);
	})), u;
}
var No = class {
	constructor(e) {
		this.createCanvas = e, this.sourceCanvas = e(), this.outputCanvas = e(), this.sourceContext = this.sourceCanvas?.getContext?.("2d", {
			alpha: !0,
			willReadFrequently: !0
		}), this.outputContext = this.outputCanvas?.getContext?.("2d", { alpha: !0 }), this.sourceWidth = 0, this.sourceHeight = 0, this.width = 0, this.height = 0, this.originX = 0, this.originY = 0, this.regionWidth = 0, this.regionHeight = 0, this.resolutionScale = 0, this.diffusion = 0, this.sampleScale = 1, this.displayWidth = 0, this.displayHeight = 0, this.displayCssWidth = 0, this.displayCssHeight = 0, this.sourceLinear = /* @__PURE__ */ new Float32Array(), this.coverageCanvas = null, this.coverageContext = null, this.sourceCoverage = /* @__PURE__ */ new Float32Array(), this.sceneCoverageMip0 = /* @__PURE__ */ new Float32Array(), this.coverageLevels = [], this.coverageLevelStorage = [], this.coverageFrameReady = !1, this.levels = [], this.levelStorage = [], this.layoutReady = !1, this.layoutVersion = 0, this.coverageLayoutVersion = -1, this.outputImageData = null, this.outputBounds = null, this.sourceReadBounds = null, this.floatBufferAllocationCount = 0, this.samplingTables = Array(33), this.available = !!(this.sourceContext && this.outputContext && typeof this.sourceContext.getImageData == "function" && typeof this.outputContext.createImageData == "function" && typeof this.outputContext.putImageData == "function");
	}
	_resizeFloatBuffer(e, t) {
		let n = e.buffer.byteLength / Float32Array.BYTES_PER_ELEMENT;
		if (n < t) {
			let e = Math.max(t, Math.ceil(n * 1.5));
			return this.floatBufferAllocationCount++, new Float32Array(e).subarray(0, t);
		}
		return e.length === t ? e : new Float32Array(e.buffer, 0, t);
	}
	_getSamplingPlan(e, t, n, r, i, a) {
		let o = this.samplingTables[e];
		if (o && o.sourceWidth === t && o.sourceHeight === n && o.outputWidth === r && o.outputHeight === i && o.offset === a) return o;
		try {
			let o = vo(t, n, r, i, a);
			return this.samplingTables[e] = o, o;
		} catch {
			return this.samplingTables[e] = null, null;
		}
	}
	_resizeLevelBuffers(e, t, n, r) {
		e.down = this._resizeFloatBuffer(e.down, t), n < r - 1 ? e.up = this._resizeFloatBuffer(e.up, t) : e.up.buffer.byteLength && (e.up = /* @__PURE__ */ new Float32Array()), n === 0 ? e.scratch = this._resizeFloatBuffer(e.scratch, t) : e.scratch.buffer.byteLength && (e.scratch = /* @__PURE__ */ new Float32Array());
	}
	_ensureCanvasCapacity(e, t, n) {
		e.width >= t && e.height >= n || (e.width = Math.max(e.width, t), e.height = Math.max(e.height, n));
	}
	_ensureCoverageSurface() {
		if (this.coverageContext) return !0;
		let e = this.createCanvas?.(), t = e?.getContext?.("2d", {
			alpha: !0,
			willReadFrequently: !0
		});
		return !e || !t || typeof t.getImageData != "function" ? !1 : (this.coverageCanvas = e, this.coverageContext = t, !0);
	}
	_ensureCoverageBuffers() {
		return this.layoutReady ? this.coverageLayoutVersion === this.layoutVersion || (this.coverageLayoutVersion = -1, this.sourceCoverage = this._resizeFloatBuffer(this.sourceCoverage, this.sourceWidth * this.sourceHeight), this.sceneCoverageMip0 = this._resizeFloatBuffer(this.sceneCoverageMip0, this.width * this.height), this.coverageLevels = this.levels.map((e, t) => {
			let n = e.width * e.height, r = this.coverageLevelStorage[t] ?? {
				width: 0,
				height: 0,
				down: /* @__PURE__ */ new Float32Array(),
				up: /* @__PURE__ */ new Float32Array(),
				scratch: /* @__PURE__ */ new Float32Array()
			};
			return r.width = e.width, r.height = e.height, this._resizeLevelBuffers(r, n, t, this.levels.length), this.coverageLevelStorage[t] = r, r;
		}), this.coverageLayoutVersion = this.layoutVersion, !0) : !1;
	}
	_resize(e, t, n, r, i, a, o) {
		let s = Z(n, .1, .75), c = Math.max(1, Math.round(e * o)), l = Math.max(1, Math.round(t * o)), u = Math.max(1, Math.floor(c * s)), d = Math.max(1, Math.floor(l * s)), f = oo(r, i, s, a), p = f.levelCount, m = 1, h = u, g = d;
		for (; m < p && (h !== 1 || g !== 1);) h = Math.max(1, h >> 1), g = Math.max(1, g >> 1), m++;
		let _ = this.layoutReady && c === this.sourceWidth && l === this.sourceHeight && u === this.width && d === this.height && m === this.levels.length;
		if (this.regionWidth = e, this.regionHeight = t, this.resolutionScale = s, this.displayWidth = r, this.displayHeight = i, this.diffusion = a, this.sampleScale = f.sampleScale, _) return !0;
		this.layoutReady = !1, this.coverageLayoutVersion = -1, this.samplingTables.fill(null), this.sourceWidth = c, this.sourceHeight = l, this.width = u, this.height = d, this._ensureCanvasCapacity(this.sourceCanvas, c, l), this._ensureCanvasCapacity(this.outputCanvas, u, d), this.sourceLinear = this._resizeFloatBuffer(this.sourceLinear, c * l * X), this.levels = Array(m), h = u, g = d;
		for (let e = 0; e < m; e++) {
			let t = h * g * X, n = this.levelStorage[e] ?? {
				width: 0,
				height: 0,
				down: /* @__PURE__ */ new Float32Array(),
				up: /* @__PURE__ */ new Float32Array(),
				scratch: /* @__PURE__ */ new Float32Array()
			};
			n.width = h, n.height = g, this._resizeLevelBuffers(n, t, e, m), this.levelStorage[e] = n, this.levels[e] = n, h = Math.max(1, h >> 1), g = Math.max(1, g >> 1);
		}
		try {
			this.outputImageData = this.outputContext.createImageData(u, d), this.outputContext.clearRect(0, 0, this.outputCanvas.width, this.outputCanvas.height), this.outputBounds = null;
		} catch {
			return this.available = !1, this.outputImageData = null, !1;
		}
		return this.layoutVersion++, this.layoutReady = !0, !0;
	}
	beginFrame(e, t, n, r, i = ro, a = 1, o = r) {
		if (this.coverageFrameReady = !1, !this.available || !r) return null;
		let s = Z(a, 1, 4);
		this.displayCssWidth = e, this.displayCssHeight = t;
		let c = Math.max(1, Math.round(e * s)), l = Math.max(1, Math.round(t * s)), u = oo(c, l, n, i).levelCount, d = Math.max(to, 2 ** Math.max(0, u - 1)), f = Z(Math.floor(r.x * s / d) * d, 0, c), p = Z(Math.floor(r.y * s / d) * d, 0, l), m = Z(Math.ceil((r.x + r.width) * s / d) * d, 0, c), h = Z(Math.ceil((r.y + r.height) * s / d) * d, 0, l), g = f / s, _ = p / s, v = m / s, y = h / s, b = v - g, x = y - _;
		if (b <= 0 || x <= 0 || !this._resize(b, x, n, c, l, i, s)) return null;
		this.originX = g, this.originY = _;
		let S = this.sourceWidth / b, C = this.sourceHeight / x, w = o ?? r, T = Z(Math.floor((w.x - g) * S) - 2, 0, this.sourceWidth), E = Z(Math.floor((w.y - _) * C) - 2, 0, this.sourceHeight), D = Z(Math.ceil((w.x + w.width - g) * S) + 2, T, this.sourceWidth), O = Z(Math.ceil((w.y + w.height - _) * C) + 2, E, this.sourceHeight);
		return this.sourceReadBounds = {
			x: T,
			y: E,
			width: D - T,
			height: O - E
		}, this.sourceContext.setTransform(1, 0, 0, 1, 0, 0), this.sourceContext.clearRect(0, 0, this.sourceWidth, this.sourceHeight), this.sourceContext.setTransform(S, 0, 0, C, -g * S, -_ * C), this.sourceContext.globalCompositeOperation = "lighter", this.sourceContext;
	}
	beginCoverageFrame(e = "scene") {
		if (this.coverageFrameReady = !1, e !== "browser-overlay" || !this.available || this.sourceWidth <= 0 || this.sourceHeight <= 0 || this.regionWidth <= 0 || this.regionHeight <= 0 || !this._ensureCoverageSurface()) return null;
		this._ensureCanvasCapacity(this.coverageCanvas, this.sourceWidth, this.sourceHeight);
		let t = this.sourceWidth / this.regionWidth, n = this.sourceHeight / this.regionHeight;
		return this.coverageContext.setTransform(1, 0, 0, 1, 0, 0), this.coverageContext.clearRect(0, 0, this.sourceWidth, this.sourceHeight), this.coverageContext.setTransform(t, 0, 0, n, -this.originX * t, -this.originY * n), this.coverageContext.globalCompositeOperation = "source-over", this.coverageFrameReady = !0, this.coverageContext;
	}
	_filterAndEncodeBloom(e, t, n) {
		for (let e = 1; e < this.levels.length; e++) {
			let r = this.levels[e - 1], i = this.levels[e], a = this._getSamplingPlan(e, r.width, r.height, i.width, i.height, 1);
			if (n[e] = Do(r.down, r.width, r.height, i.down, i.width, i.height, a), t) {
				let t = this.coverageLevels[e - 1], n = this.coverageLevels[e];
				Co(t.down, t.width, t.height, n.down, n.width, n.height, 1, null, !1, a);
			}
		}
		let r = this.levels.at(-1).down, i = n.at(-1), a = t ? this.coverageLevels.at(-1).down : null;
		for (let e = this.levels.length - 2; e >= 0; e--) {
			let n = this.levels[e], o = this.levels[e + 1], s = this._getSamplingPlan(no + e, o.width, o.height, n.width, n.height, Math.max(0, this.sampleScale) * .5);
			if (i = Oo(n.down, n.width, n.height, r, o.width, o.height, n.up, this.sampleScale, s), r = n.up, t) {
				let t = this.coverageLevels[e], n = this.coverageLevels[e + 1];
				To(t.down, t.width, t.height, a, n.width, n.height, t.up, this.sampleScale, s), a = t.up;
			}
		}
		this._clearOutputBounds();
		let o = this.levels[0].scratch, s = this._getSamplingPlan(32, this.width, this.height, this.width, this.height, Math.max(0, this.sampleScale) * .5);
		Ao(r, this.width, this.height, o, this.sampleScale, s);
		let c = null;
		t && (c = this.coverageLevels[0].scratch, Co(a, this.width, this.height, c, this.width, this.height, Math.max(0, this.sampleScale) * .5, null, !1, s));
		let l = Mo(o, this.width, this.height, i, {
			left: i.minimumX > 0 || this.originX > 0,
			top: i.minimumY > 0 || this.originY > 0,
			right: i.maximumX < this.width - 1 || this.originX + this.regionWidth < this.displayCssWidth,
			bottom: i.maximumY < this.height - 1 || this.originY + this.regionHeight < this.displayCssHeight
		});
		return ko(o, this.outputImageData.data, e.intensity, this.width, i, l, {
			outputCompositing: e.outputCompositing,
			overlayColorCompensation: e.overlayColorCompensation,
			hostCompositing: e.hostCompositing,
			overlayAlphaLimit: e.overlayAlphaLimit,
			deferOverlayAlphaLimit: !0,
			coverage: c,
			opacity: e.opacity,
			sceneCoverage: t ? this.sceneCoverageMip0 : null
		}), i;
	}
	composite(e, t) {
		if (!this.available || !this.outputImageData || this.levels.length === 0) return !1;
		let n = t.outputCompositing === "browser-overlay";
		if (n && (!this.coverageFrameReady || !this._ensureCoverageBuffers())) return !1;
		let r = this.sourceReadBounds ?? {
			x: 0,
			y: 0,
			width: this.sourceWidth,
			height: this.sourceHeight
		}, i = null, a = null;
		if (r.width > 0 && r.height > 0) {
			let e, o;
			try {
				e = this.sourceContext.getImageData(r.x, r.y, r.width, r.height), n && (o = this.coverageContext.getImageData(r.x, r.y, r.width, r.height));
			} catch {
				return this.available = !1, !1;
			}
			i = co(e.data, this.sourceLinear, t.encodingRange, r.width, r.height, this.sourceWidth, r.x, r.y), n && (a = lo(o.data, this.sourceCoverage, r.width, r.height, this.sourceWidth, r.x, r.y));
		} else this.sourceLinear.fill(0), n && this.sourceCoverage.fill(0);
		this.coverageFrameReady = !1;
		let o = this.levels[0], s = n ? this.coverageLevels[0] : null, c = [], l = this._getSamplingPlan(0, this.sourceWidth, this.sourceHeight, o.width, o.height, 1);
		if (c[0] = Eo(this.sourceLinear, this.sourceWidth, this.sourceHeight, o.down, o.width, o.height, O(t.threshold), t.softKnee, k(t.clamp), !0, 1, i, s?.down, l), n && wo(this.sourceCoverage, this.sourceWidth, this.sourceHeight, this.sceneCoverageMip0, s.width, s.height, 1, a, l), !c[0]) return this._clearOutputBounds(), this._drawOutput(e);
		let u;
		return D(t.intensity) === 0 ? (this._clearOutputBounds(), u = this.levels.length === 1 ? c[0] : {
			minimumX: 0,
			minimumY: 0,
			maximumX: this.width - 1,
			maximumY: this.height - 1
		}, this.outputImageData.data.fill(0)) : u = this._filterAndEncodeBloom(t, n, c), this.outputBounds = u, this.outputContext.putImageData(this.outputImageData, 0, 0, u.minimumX, u.minimumY, u.maximumX - u.minimumX + 1, u.maximumY - u.minimumY + 1), this._drawOutput(e) ? (n && !K(t.hostCompositing) && t.enforceOverlayAlphaLimit === !0 && this._limitTransparentOverlayAlpha(e, t.overlayAlphaLimit), !0) : !1;
	}
	_drawOutput(e) {
		return e.imageSmoothingEnabled = !0, e.imageSmoothingQuality = "high", e.drawImage(this.outputCanvas, 0, 0, this.width, this.height, this.originX, this.originY, this.regionWidth, this.regionHeight), !0;
	}
	drawCurrentOutput(e) {
		return !e || !this.outputCanvas ? !1 : this._drawOutput(e);
	}
	_limitTransparentOverlayAlpha(e, t) {
		if (Math.round(io(t ?? 1) * 255) === 255 && e?.getContextAttributes?.()?.willReadFrequently === !0 || !this.outputBounds || typeof e?.getImageData != "function" || typeof e?.putImageData != "function") return;
		let n = e.canvas, r = this.sourceWidth / Math.max(1, this.regionWidth), i = this.sourceHeight / Math.max(1, this.regionHeight), a = this.sourceWidth / Math.max(1, this.width), o = this.sourceHeight / Math.max(1, this.height);
		if (!Number.isFinite(n?.width) || !Number.isFinite(n?.height) || !Number.isFinite(r) || !Number.isFinite(i) || !Number.isFinite(a) || !Number.isFinite(o)) return;
		let s = this.outputBounds, c = Z(Math.floor(this.originX * r + (s.minimumX - 1) * a), 0, n.width), l = Z(Math.floor(this.originY * i + (s.minimumY - 1) * o), 0, n.height), u = Z(Math.ceil(this.originX * r + (s.maximumX + 2) * a), c, n.width), d = Z(Math.ceil(this.originY * i + (s.maximumY + 2) * o), l, n.height), f = u - c, p = d - l;
		f <= 0 || p <= 0 || er(e, {
			minimumX: c,
			minimumY: l,
			maximumX: u - 1,
			maximumY: d - 1
		}, t);
	}
	_clearOutputBounds() {
		if (!this.outputBounds) return;
		let e = this.outputBounds;
		this.outputContext.clearRect(e.minimumX, e.minimumY, e.maximumX - e.minimumX + 1, e.maximumY - e.minimumY + 1), this.outputBounds = null;
	}
	releaseFrameResources() {
		this.sourceCanvas.width = 0, this.sourceCanvas.height = 0, this.outputCanvas.width = 0, this.outputCanvas.height = 0, this.coverageCanvas && (this.coverageCanvas.width = 0, this.coverageCanvas.height = 0), this.sourceLinear = /* @__PURE__ */ new Float32Array(), this.sourceCoverage = /* @__PURE__ */ new Float32Array(), this.sceneCoverageMip0 = /* @__PURE__ */ new Float32Array(), this.coverageCanvas = null, this.coverageContext = null, this.coverageLevels = [], this.coverageLevelStorage = [], this.coverageFrameReady = !1, this.levels = [], this.levelStorage = [], this.layoutReady = !1, this.layoutVersion = 0, this.coverageLayoutVersion = -1, this.outputImageData = null, this.outputBounds = null, this.samplingTables = [], this.sourceReadBounds = null;
	}
	destroy() {
		this.releaseFrameResources(), this.available = !1;
	}
}, Po = 5, Fo = "#version 300 es\nprecision highp float;\n\nout vec2 v_uv;\n\nvoid main()\n{\n  vec2 positions[3] = vec2[](\n    vec2(-1.0, -1.0),\n    vec2(3.0, -1.0),\n    vec2(-1.0, 3.0)\n  );\n  vec2 position = positions[gl_VertexID];\n\n  gl_Position = vec4(position, 0.0, 1.0);\n  v_uv = position * 0.5 + 0.5;\n}\n", Io = "#version 300 es\nprecision highp float;\n\nlayout(location = 0) in vec2 a_position;\nlayout(location = 1) in vec2 a_uv;\nlayout(location = 2) in float a_particleAlpha;\n\nuniform vec2 u_displaySize;\n\nout vec2 v_uv;\nout float v_particleAlpha;\n\nvoid main()\n{\n  vec2 normalized = a_position / u_displaySize;\n\n  gl_Position = vec4(\n    normalized.x * 2.0 - 1.0,\n    1.0 - normalized.y * 2.0,\n    0.0,\n    1.0\n  );\n  v_uv = a_uv;\n  v_particleAlpha = a_particleAlpha;\n}\n", Lo = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_circle;\n\nin vec2 v_uv;\nin float v_particleAlpha;\nout vec4 outColor;\n\nvoid main()\n{\n  // Circle_01 以 sRGB 导入；SRGB8_ALPHA8 在采样时恢复 Shader 读取的线性 R。\n  float coverage = texture(u_circle, v_uv).r *\n    clamp(v_particleAlpha, 0.0, 1.0);\n\n  outColor = vec4(coverage, 0.0, 0.0, coverage);\n}\n", Ro = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_effect;\nuniform sampler2D u_bloom;\nuniform bool u_hasBloom;\nuniform sampler2D u_coverage;\nuniform sampler2D u_background;\nuniform vec2 u_backgroundUvScale;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nfloat linearToSrgb(float value)\n{\n  float linear = clamp(value, 0.0, 1.0);\n\n  if (linear <= 0.0031308)\n  {\n    return linear * 12.92;\n  }\n\n  return 1.055 * pow(linear, 1.0 / 2.4) - 0.055;\n}\n\nfloat solveOverlayAlpha(float background, float target)\n{\n  if (target > background)\n  {\n    return (target - background) / max(1.0 - background, 0.000001);\n  }\n\n  if (target < background)\n  {\n    return (background - target) / max(background, 0.000001);\n  }\n\n  return 0.0;\n}\n\nvoid main()\n{\n  // DOM Canvas 上传保持顶行原点，所有浏览器统一在 Shader 中翻转。\n  vec2 canvasUv = vec2(v_uv.x, 1.0 - v_uv.y);\n  vec3 effectLinear = texture(u_effect, canvasUv).rgb;\n  if (u_hasBloom)\n  {\n    // 原生光晕以 sRGB 保存，采样器恢复线性能量，避免低亮度先量化为\n    // 8 位 Linear 后被最终 Gamma 编码放大成色带和可见抖动。\n    effectLinear += texture(u_bloom, canvasUv).rgb;\n  }\n  float coverage = clamp(texture(u_coverage, v_uv).r, 0.0, 1.0);\n  vec2 backgroundUv = (v_uv - 0.5) * u_backgroundUvScale + 0.5;\n\n  backgroundUv.y = 1.0 - backgroundUv.y;\n\n  vec3 backgroundLinear = texture(u_background, backgroundUv).rgb;\n  vec3 linear = effectLinear + backgroundLinear * (1.0 - coverage);\n  vec3 targetSrgb = vec3(\n    linearToSrgb(linear.r),\n    linearToSrgb(linear.g),\n    linearToSrgb(linear.b)\n  );\n  vec3 backgroundSrgb = vec3(\n    linearToSrgb(backgroundLinear.r),\n    linearToSrgb(backgroundLinear.g),\n    linearToSrgb(backgroundLinear.b)\n  );\n  vec3 difference = abs(targetSrgb - backgroundSrgb);\n\n  if (max(max(difference.r, difference.g), difference.b) <= 0.00001)\n  {\n    outColor = vec4(0.0);\n    return;\n  }\n\n  vec3 channelAlpha = vec3(\n    solveOverlayAlpha(backgroundSrgb.r, targetSrgb.r),\n    solveOverlayAlpha(backgroundSrgb.g, targetSrgb.g),\n    solveOverlayAlpha(backgroundSrgb.b, targetSrgb.b)\n  );\n  float overlayAlpha = clamp(\n    max(max(channelAlpha.r, channelAlpha.g), channelAlpha.b),\n    0.0,\n    1.0\n  );\n  vec3 premultiplied = targetSrgb -\n    backgroundSrgb * (1.0 - overlayAlpha);\n\n  outColor = vec4(\n    clamp(premultiplied, vec3(0.0), vec3(overlayAlpha)),\n    overlayAlpha\n  );\n}\n";
function zo(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
function Bo(e) {
	if (!e) return null;
	let t, n;
	try {
		t = e.naturalWidth ?? e.videoWidth ?? e.displayWidth ?? e.width, n = e.naturalHeight ?? e.videoHeight ?? e.displayHeight ?? e.height;
	} catch {
		return null;
	}
	return !Number.isFinite(t) || !Number.isFinite(n) || t <= 0 || n <= 0 ? null : {
		width: t,
		height: n
	};
}
function Vo(e, t, n) {
	let r = e.createShader(t);
	if (!r) throw Error("Canvas Scene Final Pass 无法创建 Shader");
	if (e.shaderSource(r, n), e.compileShader(r), !e.getShaderParameter(r, e.COMPILE_STATUS)) {
		let t = e.getShaderInfoLog(r) || "未知编译错误";
		throw e.deleteShader(r), Error(t);
	}
	return r;
}
function Ho(e, t, n) {
	let r = Vo(e, e.VERTEX_SHADER, t), i = Vo(e, e.FRAGMENT_SHADER, n), a = e.createProgram();
	if (!a) throw e.deleteShader(r), e.deleteShader(i), Error("Canvas Scene Final Pass 无法创建 Program");
	if (e.attachShader(a, r), e.attachShader(a, i), e.linkProgram(a), e.deleteShader(r), e.deleteShader(i), !e.getProgramParameter(a, e.LINK_STATUS)) {
		let t = e.getProgramInfoLog(a) || "未知链接错误";
		throw e.deleteProgram(a), Error(t);
	}
	return a;
}
function Uo(e, t, n) {
	e.bindTexture(e.TEXTURE_2D, t), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, n), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, n), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.CLAMP_TO_EDGE), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.CLAMP_TO_EDGE);
}
var Wo = class {
	constructor(e) {
		this.canvas = e, this.gl = null, this.available = !1, this.contextLost = !1, this.destroyed = !1, this.displayWidth = 1, this.displayHeight = 1, this.dpr = 1, this.width = 0, this.height = 0, this.maximumTextureSize = 0, this.maximumViewportWidth = 0, this.maximumViewportHeight = 0, this.failedResizeSignature = null, this.finalProgram = null, this.coverageProgram = null, this.fullscreenVao = null, this.coverageVao = null, this.coverageBuffer = null, this.effectTexture = null, this.bloomTexture = null, this.coverageTexture = null, this.coverageFramebuffer = null, this.circleTexture = null, this.backgroundTexture = null, this.backgroundSource = null, this.backgroundWidth = 0, this.backgroundHeight = 0, this.backgroundUploadRetryPending = !1, this.coverageVertexCount = 0, this.coverageVertexData = /* @__PURE__ */ new Float32Array(240), this._onContextLost = this._handleContextLost.bind(this), this._onContextRestored = this._handleContextRestored.bind(this), this.canvas?.addEventListener?.("webglcontextlost", this._onContextLost), this.canvas?.addEventListener?.("webglcontextrestored", this._onContextRestored), this._initialize();
	}
	get hasSceneBackground() {
		return this.backgroundTexture !== null;
	}
	_discardPendingErrors() {
		let e = this.gl;
		if (e) {
			for (let t = 0; t < 8; t++) if (e.getError() === e.NO_ERROR) return;
		}
	}
	_initialize() {
		if (!this.destroyed) try {
			let e = this.canvas?.getContext?.("webgl2", {
				alpha: !0,
				antialias: !1,
				depth: !1,
				stencil: !1,
				premultipliedAlpha: !0,
				preserveDrawingBuffer: !1,
				powerPreference: "high-performance"
			});
			if (!e) {
				this.available = !1;
				return;
			}
			this.gl = e, this.failedResizeSignature = null, this.maximumTextureSize = e.getParameter(e.MAX_TEXTURE_SIZE);
			let t = e.getParameter(e.MAX_VIEWPORT_DIMS);
			if (this.maximumViewportWidth = t?.[0] ?? this.maximumTextureSize, this.maximumViewportHeight = t?.[1] ?? this.maximumTextureSize, this.finalProgram = Ho(e, Fo, Ro), this.coverageProgram = Ho(e, Io, Lo), this.fullscreenVao = e.createVertexArray(), this.coverageVao = e.createVertexArray(), this.coverageBuffer = e.createBuffer(), this.circleTexture = e.createTexture(), !this.fullscreenVao || !this.coverageVao || !this.coverageBuffer || !this.circleTexture) throw Error("Canvas Scene Final Pass 资源分配失败");
			e.bindVertexArray(this.coverageVao), e.bindBuffer(e.ARRAY_BUFFER, this.coverageBuffer);
			let n = Po * Float32Array.BYTES_PER_ELEMENT;
			e.enableVertexAttribArray(0), e.vertexAttribPointer(0, 2, e.FLOAT, !1, n, 0), e.enableVertexAttribArray(1), e.vertexAttribPointer(1, 2, e.FLOAT, !1, n, 2 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(2), e.vertexAttribPointer(2, 1, e.FLOAT, !1, n, 4 * Float32Array.BYTES_PER_ELEMENT), e.bindVertexArray(null), e.bindBuffer(e.ARRAY_BUFFER, null), Uo(e, this.circleTexture, e.LINEAR), e.texImage2D(e.TEXTURE_2D, 0, e.SRGB8_ALPHA8, 512, 512, 0, e.RGBA, e.UNSIGNED_BYTE, R), e.bindTexture(e.TEXTURE_2D, null), this.contextLost = !1, this.available = !0;
			let r = this.width, i = this.height;
			this.width = 0, this.height = 0, r > 0 && i > 0 && this._allocateFrameResources(r, i), this.backgroundSource && (this.backgroundUploadRetryPending = !this._replaceBackgroundTexture(this.backgroundSource));
		} catch (e) {
			console.warn("[BAClickFX] Canvas Scene Final Pass 初始化失败:", e), this.available = !1, this._deleteResources();
		}
	}
	_deleteFrameResources() {
		let e = this.gl;
		e && !this.contextLost && (e.deleteTexture(this.effectTexture), e.deleteTexture(this.bloomTexture), e.deleteTexture(this.coverageTexture), e.deleteFramebuffer(this.coverageFramebuffer)), this.effectTexture = null, this.bloomTexture = null, this.coverageTexture = null, this.coverageFramebuffer = null;
	}
	releaseFrameResources() {
		this._deleteFrameResources(), this.beginFrame(), this.displayWidth = 1, this.displayHeight = 1, this.dpr = 1, this.width = 0, this.height = 0, this.failedResizeSignature = null, this.canvas && (this.canvas.width !== 1 || this.canvas.height !== 1) && (this.canvas.width = 1, this.canvas.height = 1);
	}
	_deleteResources() {
		let e = this.gl;
		this._deleteFrameResources(), e && !this.contextLost && (e.deleteProgram(this.finalProgram), e.deleteProgram(this.coverageProgram), e.deleteVertexArray(this.fullscreenVao), e.deleteVertexArray(this.coverageVao), e.deleteBuffer(this.coverageBuffer), e.deleteTexture(this.circleTexture), e.deleteTexture(this.backgroundTexture)), this.finalProgram = null, this.coverageProgram = null, this.fullscreenVao = null, this.coverageVao = null, this.coverageBuffer = null, this.circleTexture = null, this.backgroundTexture = null;
	}
	_createFrameResources(e, t) {
		let n = this.gl, r = n.createTexture(), i = n.createTexture(), a = n.createFramebuffer();
		if (!r || !i || !a) return n.deleteTexture(r), n.deleteTexture(i), n.deleteFramebuffer(a), null;
		try {
			this._discardPendingErrors(), Uo(n, r, n.NEAREST), n.texImage2D(n.TEXTURE_2D, 0, n.RGBA8, e, t, 0, n.RGBA, n.UNSIGNED_BYTE, null), Uo(n, i, n.NEAREST), n.texImage2D(n.TEXTURE_2D, 0, n.R8, e, t, 0, n.RED, n.UNSIGNED_BYTE, null), n.bindFramebuffer(n.FRAMEBUFFER, a), n.framebufferTexture2D(n.FRAMEBUFFER, n.COLOR_ATTACHMENT0, n.TEXTURE_2D, i, 0);
			let o = n.checkFramebufferStatus(n.FRAMEBUFFER), s = n.getError();
			if (o !== n.FRAMEBUFFER_COMPLETE || s !== n.NO_ERROR) throw Error(`Coverage FBO 状态 ${o}，错误码 ${s}`);
			return {
				effectTexture: r,
				coverageTexture: i,
				coverageFramebuffer: a
			};
		} catch (e) {
			return console.warn("[BAClickFX] Canvas Scene 帧资源分配失败:", e), n.deleteTexture(r), n.deleteTexture(i), n.deleteFramebuffer(a), null;
		} finally {
			n.bindTexture(n.TEXTURE_2D, null), n.bindFramebuffer(n.FRAMEBUFFER, null);
		}
	}
	_allocateFrameResources(e, t) {
		let n = this._createFrameResources(e, t);
		return n ? (this._deleteFrameResources(), this.effectTexture = n.effectTexture, this.coverageTexture = n.coverageTexture, this.coverageFramebuffer = n.coverageFramebuffer, this.width = e, this.height = t, !0) : !1;
	}
	resize(e, t, n) {
		if (!this.available || !this.gl || this.contextLost) return !1;
		let r = Math.max(1, e), i = Math.max(1, t), a = zo(n, 1, 4), o = Math.max(1, Math.round(r * a)), s = Math.max(1, Math.round(i * a)), c = `${o}:${s}`;
		return this.displayWidth = r, this.displayHeight = i, this.dpr = a, c === this.failedResizeSignature ? !1 : o > this.maximumTextureSize || s > this.maximumTextureSize || o > this.maximumViewportWidth || s > this.maximumViewportHeight ? (this.failedResizeSignature = c, !1) : this.backgroundUploadRetryPending && (this.backgroundUploadRetryPending = !1, !this._replaceBackgroundTexture(this.backgroundSource)) ? !1 : o === this.width && s === this.height && this.effectTexture && this.coverageTexture && this.coverageFramebuffer ? (this.failedResizeSignature = null, !0) : this._allocateFrameResources(o, s) ? (this.canvas.width = o, this.canvas.height = s, this.failedResizeSignature = null, !0) : (this.failedResizeSignature = c, !1);
	}
	_createBackgroundTexture(e) {
		let t = this.gl, n = t?.createTexture();
		if (!t || !n) return null;
		let r = t.getParameter(t.UNPACK_FLIP_Y_WEBGL), i = t.getParameter(t.UNPACK_PREMULTIPLY_ALPHA_WEBGL), a = t.getParameter(t.UNPACK_COLORSPACE_CONVERSION_WEBGL);
		try {
			this._discardPendingErrors(), Uo(t, n, t.LINEAR), t.pixelStorei(t.UNPACK_FLIP_Y_WEBGL, !1), t.pixelStorei(t.UNPACK_PREMULTIPLY_ALPHA_WEBGL, !1), t.pixelStorei(t.UNPACK_COLORSPACE_CONVERSION_WEBGL, t.NONE), t.texImage2D(t.TEXTURE_2D, 0, t.SRGB8_ALPHA8, t.RGBA, t.UNSIGNED_BYTE, e);
			let r = t.getError();
			if (r !== t.NO_ERROR) throw Error(`背景纹理上传错误码 ${r}`);
			return n;
		} catch (e) {
			return console.warn("[BAClickFX] Canvas Scene 背景上传失败:", e), t.deleteTexture(n), null;
		} finally {
			t.pixelStorei(t.UNPACK_FLIP_Y_WEBGL, r), t.pixelStorei(t.UNPACK_PREMULTIPLY_ALPHA_WEBGL, i), t.pixelStorei(t.UNPACK_COLORSPACE_CONVERSION_WEBGL, a), t.bindTexture(t.TEXTURE_2D, null);
		}
	}
	_replaceBackgroundTexture(e) {
		let t = Bo(e);
		if (!t || !this.gl || this.contextLost) return !1;
		let n = this._createBackgroundTexture(e);
		return n ? (this.gl.deleteTexture(this.backgroundTexture), this.backgroundTexture = n, this.backgroundSource = e, this.backgroundWidth = t.width, this.backgroundHeight = t.height, this.backgroundUploadRetryPending = !1, this.failedResizeSignature = null, !0) : !1;
	}
	setCompositingReference(e, t = {}) {
		if (t.fit !== void 0 && t.fit !== "cover") return !1;
		if (e === null) return this.gl?.deleteTexture(this.backgroundTexture), this.backgroundTexture = null, this.backgroundSource = null, this.backgroundWidth = 0, this.backgroundHeight = 0, this.backgroundUploadRetryPending = !1, this.failedResizeSignature = null, !0;
		let n = Bo(e);
		return n ? this.contextLost || !this.gl ? (this.backgroundSource = e, this.backgroundWidth = n.width, this.backgroundHeight = n.height, this.backgroundUploadRetryPending = !0, !0) : this._replaceBackgroundTexture(e) : !1;
	}
	beginFrame() {
		this.coverageVertexCount = 0;
	}
	_ensureCoverageVertexCapacity(e) {
		let t = (this.coverageVertexCount + e) * Po;
		if (t <= this.coverageVertexData.length) return;
		let n = this.coverageVertexData.length;
		for (; n < t;) n = Math.ceil(n * 1.5);
		let r = new Float32Array(n);
		r.set(this.coverageVertexData.subarray(0, this.coverageVertexCount * Po)), this.coverageVertexData = r;
	}
	_appendCoverageVertex(e, t, n, r, i) {
		let a = this.coverageVertexCount * Po;
		this.coverageVertexData[a] = e, this.coverageVertexData[a + 1] = t, this.coverageVertexData[a + 2] = n, this.coverageVertexData[a + 3] = r, this.coverageVertexData[a + 4] = zo(i, 0, 1), this.coverageVertexCount++;
	}
	addCoverageDisk(e, t, n, r, i = 0) {
		if (n <= 0 || r <= 0) return;
		let a = Number.isFinite(i) ? i : 0, o = Math.cos(a), s = Math.sin(a), c = (n, i, a, c) => {
			this._appendCoverageVertex(e + n * o - i * s, t + n * s + i * o, a, c, r);
		};
		this._ensureCoverageVertexCapacity(6), c(-n, -n, 0, 0), c(n, -n, 1, 0), c(n, n, 1, 1), c(-n, -n, 0, 0), c(n, n, 1, 1), c(-n, n, 0, 1);
	}
	_uploadEffectCanvas(e, t = this.effectTexture, n = !1) {
		let r = this.gl, i = r.getParameter(r.UNPACK_FLIP_Y_WEBGL), a = r.getParameter(r.UNPACK_PREMULTIPLY_ALPHA_WEBGL), o = r.getParameter(r.UNPACK_COLORSPACE_CONVERSION_WEBGL);
		try {
			return this._discardPendingErrors(), r.bindTexture(r.TEXTURE_2D, t), r.pixelStorei(r.UNPACK_FLIP_Y_WEBGL, !1), r.pixelStorei(r.UNPACK_PREMULTIPLY_ALPHA_WEBGL, !0), r.pixelStorei(r.UNPACK_COLORSPACE_CONVERSION_WEBGL, r.NONE), n ? r.texImage2D(r.TEXTURE_2D, 0, r.SRGB8_ALPHA8, r.RGBA, r.UNSIGNED_BYTE, e) : r.texSubImage2D(r.TEXTURE_2D, 0, 0, 0, r.RGBA, r.UNSIGNED_BYTE, e), r.getError() === r.NO_ERROR;
		} catch {
			return !1;
		} finally {
			r.pixelStorei(r.UNPACK_FLIP_Y_WEBGL, i), r.pixelStorei(r.UNPACK_PREMULTIPLY_ALPHA_WEBGL, a), r.pixelStorei(r.UNPACK_COLORSPACE_CONVERSION_WEBGL, o), r.bindTexture(r.TEXTURE_2D, null);
		}
	}
	_drawCoverage() {
		let e = this.gl;
		e.bindFramebuffer(e.FRAMEBUFFER, this.coverageFramebuffer), e.viewport(0, 0, this.width, this.height), e.disable(e.DEPTH_TEST), e.disable(e.SCISSOR_TEST), e.disable(e.CULL_FACE), e.clearColor(0, 0, 0, 0), e.clear(e.COLOR_BUFFER_BIT), this.coverageVertexCount !== 0 && (e.enable(e.BLEND), e.blendEquation(e.FUNC_ADD), e.blendFunc(e.ONE, e.ONE_MINUS_SRC_ALPHA), e.useProgram(this.coverageProgram), e.uniform2f(e.getUniformLocation(this.coverageProgram, "u_displaySize"), this.displayWidth, this.displayHeight), e.activeTexture(e.TEXTURE0), e.bindTexture(e.TEXTURE_2D, this.circleTexture), e.uniform1i(e.getUniformLocation(this.coverageProgram, "u_circle"), 0), e.bindVertexArray(this.coverageVao), e.bindBuffer(e.ARRAY_BUFFER, this.coverageBuffer), e.bufferData(e.ARRAY_BUFFER, this.coverageVertexData.subarray(0, this.coverageVertexCount * Po), e.DYNAMIC_DRAW), e.drawArrays(e.TRIANGLES, 0, this.coverageVertexCount));
	}
	_getBackgroundUvScale() {
		let e = this.backgroundWidth / this.backgroundHeight, t = this.displayWidth / this.displayHeight;
		return e > t ? [t / e, 1] : [1, e / t];
	}
	_drawFinal(e = !1) {
		let t = this.gl, n = this._getBackgroundUvScale();
		t.bindFramebuffer(t.FRAMEBUFFER, null), t.viewport(0, 0, this.width, this.height), t.disable(t.BLEND), t.disable(t.DEPTH_TEST), t.disable(t.SCISSOR_TEST), t.disable(t.CULL_FACE), t.clearColor(0, 0, 0, 0), t.clear(t.COLOR_BUFFER_BIT), t.useProgram(this.finalProgram), t.activeTexture(t.TEXTURE0), t.bindTexture(t.TEXTURE_2D, this.effectTexture), t.uniform1i(t.getUniformLocation(this.finalProgram, "u_effect"), 0), t.activeTexture(t.TEXTURE1), t.bindTexture(t.TEXTURE_2D, this.coverageTexture), t.uniform1i(t.getUniformLocation(this.finalProgram, "u_coverage"), 1), t.activeTexture(t.TEXTURE2), t.bindTexture(t.TEXTURE_2D, this.backgroundTexture), t.uniform1i(t.getUniformLocation(this.finalProgram, "u_background"), 2), t.activeTexture(t.TEXTURE3), t.bindTexture(t.TEXTURE_2D, this.bloomTexture ?? this.effectTexture), t.uniform1i(t.getUniformLocation(this.finalProgram, "u_bloom"), 3), t.uniform1i(t.getUniformLocation(this.finalProgram, "u_hasBloom"), +!!e), t.uniform2f(t.getUniformLocation(this.finalProgram, "u_backgroundUvScale"), n[0], n[1]), t.bindVertexArray(this.fullscreenVao), t.drawArrays(t.TRIANGLES, 0, 3);
	}
	render(e, t = null) {
		if (!this.available || this.contextLost || !this.gl || !this.effectTexture || !this.coverageTexture || !this.coverageFramebuffer || !this.backgroundTexture || e?.width !== this.width || e?.height !== this.height || !this._uploadEffectCanvas(e)) return !1;
		try {
			if (this._discardPendingErrors(), t) {
				if (!this.bloomTexture) {
					if (this.bloomTexture = this.gl.createTexture(), !this.bloomTexture) return !1;
					Uo(this.gl, this.bloomTexture, this.gl.LINEAR);
				}
				if (!this._uploadEffectCanvas(t, this.bloomTexture, !0)) return !1;
			}
			return this._drawCoverage(), this._drawFinal(t !== null), this.gl.flush(), this.gl.getError() === this.gl.NO_ERROR;
		} catch {
			return !1;
		}
	}
	clear() {
		this.gl && !this.contextLost && (this.gl.bindFramebuffer(this.gl.FRAMEBUFFER, null), this.gl.viewport(0, 0, this.canvas.width, this.canvas.height), this.gl.clearColor(0, 0, 0, 0), this.gl.clear(this.gl.COLOR_BUFFER_BIT));
	}
	_handleContextLost(e) {
		e?.preventDefault?.(), this.contextLost = !0, this.available = !1, this.finalProgram = null, this.coverageProgram = null, this.fullscreenVao = null, this.coverageVao = null, this.coverageBuffer = null, this.effectTexture = null, this.bloomTexture = null, this.coverageTexture = null, this.coverageFramebuffer = null, this.circleTexture = null, this.backgroundTexture = null, this.failedResizeSignature = null, this.backgroundUploadRetryPending = this.backgroundSource !== null;
	}
	_handleContextRestored() {
		this.contextLost = !1, this._initialize(), this.failedResizeSignature = null;
	}
	destroy() {
		this.destroyed || (this.destroyed = !0, this.canvas?.removeEventListener?.("webglcontextlost", this._onContextLost), this.canvas?.removeEventListener?.("webglcontextrestored", this._onContextRestored), this._deleteResources(), this.coverageVertexData = /* @__PURE__ */ new Float32Array(), this.coverageVertexCount = 0, this.available = !1, this.gl = null, this.backgroundSource = null, this.backgroundWidth = 0, this.backgroundHeight = 0, this.backgroundUploadRetryPending = !1);
	}
};
//#endregion
//#region src/ring-mesh.js
function Go(e, t, n) {
	let r = Pe(Uint8Array.from(atob(e), (e) => e.charCodeAt(0))), i = t ? 4 : 2;
	if (r.length !== n * i) throw Error("Invalid ring mesh length");
	let a = new DataView(r.buffer, r.byteOffset, r.byteLength), o = t ? new Float32Array(n) : new Uint16Array(n);
	for (let e = 0; e < n; e++) o[e] = t ? a.getFloat32(e * i, !0) : a.getUint16(e * i, !0);
	return o;
}
var Ko = Go("XZYDmF1JEIVHsW3bNu5kFdu2bbzYxiC2bSfvdmzbtm2dOlPby/D//jRPV92d+0u6blyP44P/frvlcTrG9i8cfth5b/f+I8iK3hzgyM903kPedvv6WybetX7V3OCRw+y/FZ5zbogb5Us3slK3e9JbHn+26yk92DLx4r7c69Yf0o6swp2u9Oa3OuVWC/JYJt7TOq/dKfsbk1W/25Fey3o+pne6TpaJd7VQdJPzajWyuvfa0gsolcBMbNXEMvGmt0xt/O79Sdb4fkt6y9yspnu/KpaJ9y4gn3kbkI+s5YOm9NqMCTStxwRaJl7AvT/NtJapydo/bEgPY5klblbLxMPazJVC0cm6PqpLb0KrJsa/VALLxMNezZM6r4sL6/24Jj3s1bSo5+Moo4ezM/Fe7qU38ElVelWDPGZRq1OWiYe7MLnmhpANf1qRXp/Sg82K+LMtE88b12P27C9JNvZZWXpBI4eZe/2qWSYeMmDyeQ8VExb0vCS9bv1HmETDzlsmHlZgfPS/qS9+p1c6/UhTsnqKPMrotcB4fuaQV1jIS4deZ4z3dfh5y8TbiPVNOVDSFTbzVRF647C+Xf2rWSbet8/dTPDcELIFrwuEjYf9xkww2zLxyuL82iODwpa9yUMvEOf3AxlURm8w7qNg3ddka9/moNcU9zEeGVRGLxHu9xsyKGzzuyz0uuN+05dKYBnzfPdPsxkZFOZ9n4FePeRln5vVMuYZ+YsSLh/Zvg9p6FVA/gbhpzJ6gzBWAmRQ2JGPKeiNx1ijMKYyenuxthJYo7Azn5LQe1oygZmLNSqj5+K9zceehV36nIBeRex1CPasjN6LF3vdFjhDYTe/xKHnwdnVDfJYJl4M3EUMZFDY/a8x6A0LqweWiTcKdWh3XA/Zs29R6C1EfQnBHSujd33nIW8HZEbYm+8R6G0bet6LDFrGead9zvt3Bj//8KeX7ZpPPsmgMnq1kWVkmuznz5/FxSuILOt4ZOIdwNvw6vqi+n2iJ29jEtdHRi8b3loU3W/igFf0FuKt9eZ+yehFwdttrOeXIfwjelPwdqvz/MjoXUYtmKn3kTfiLXr1UAv68T7I6J1CbSmo91si8iV6H0smcEJ5v2T0xqFWRdO8VIx6it401Kp+zAsZvQeofb6av/rRD9Gri9rXnfkjo/fp7p/OEs1zq5i76LVGLd3IPJPRy4Da/FDfR/fYW+kNR22OyfdBRm8Can14fW+D4q6l1wm1vhsyqIxeLfSOPPp+x8VfSq8cescuZFAZvfDoRRW1HkxNOJdeT/Sig8igMno70QO/IYPCFiWeSg936yRifSGj1xY9cDF6obD1SSfS64peOWLYecu0/jmLe9bcJGxn8pH0kD0nsHBdy8RDlp2TO8Pq6eGUA+lJ71059Lxl4uFtOEFan1f+2YleCNa3FhlURi869ptU6/2e0o3oSe8NQQaV0WuC8/PV/nG1fCV6tXB+E5BBZfSQPeeS9qO3lQPp9cd91EcGldErgPs9o/0tco2c9JA95ysyqIxeJPTeIO2XqeukpOdBXuYig8rofUb+Xmj/LdQgJr2OyF8z/FRGbzbG+oEMCqvWxIfeaozVBWMqo3cTa8uu3weXj90qJl4E9N6xrZpYxr6PvYbo90b487votcFee2HPyuglx9nV0++XAtfn0luOs0MPtky8IriLSPo91Or+QHobwuqBZeKdCasvZEWulqD3AneLHmyZeJXC6hVZ6FNfejlQr5AZy9jfXmaX+kd28+OQopx3ZOa8ZdKPtOz/33Xi/O/7j0y8Xw==", !0, 650), qo = Go("DMWDEQNAAACwr23btrX/Xs0hCSESoiGEmOMMTDjJOFNOM8mMs0wz5zyzLLjIPEsus8iKqyyz5jqrbLjJOltus8mOu2yz5z67HHjIPkcec8iJpxxz5jmnXHjJOVdec8mNt1xz5z23PPjIPU8+88iLrzzz5juvfPjJO19+88mPv3zz928oHowjAAAAgM1V233btm1t/jkkvuctH/zIez75mY988Suf+eZ3vvLDn3znl7/5yR//8pt//ucvAw7ynyGHGWTEUYYZc5xRJpxknCmnmWTGWaaZc55ZFlxkniWXWWTFVZZZc51VNtxknS232WTHXbbZc59dDjxknyOPOeTEU44585xTLrzknCuvueTGW665855bHnzkniefeeTFVw==", !1, 384), Jo = .0005000000237487257, Yo = .999500036239624, Xo = 1.0636684, Zo = Ko[645], Qo = Ko[646], $o = Math.hypot(Zo, Qo), es = Zo / $o, ts = Qo / $o, ns = 6, rs = 8, is = 9, as = 9, os = 9, ss = 4096, cs = 16, ls = 1e-5, us = Object.freeze([
	[
		0,
		1,
		1
	],
	[
		.84,
		1,
		1
	],
	[
		.88,
		1,
		1
	],
	[
		.885,
		.356400144,
		.127021063
	],
	[
		.89,
		.171441101,
		.029392051
	],
	[
		.895,
		.102241733,
		.010453372
	],
	[
		.9,
		.063010018,
		.003970262
	],
	[
		.905,
		.015208514,
		231299e-9
	],
	[
		.91,
		.005181517,
		26848e-9
	],
	[
		.915,
		.001517635,
		2303e-9
	],
	[
		.92,
		0,
		0
	],
	[
		1,
		0,
		0
	]
]);
function Q(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
var ds = class {
	constructor(e) {
		this.canvas = e, this.sceneEnabled = !0, this.gl = null, this.available = !1, this.contextLost = !1, this.displayWidth = 1, this.displayHeight = 1, this.sourceWidth = 0, this.sourceHeight = 0, this.width = 0, this.height = 0, this.dpr = 1, this.resolutionScale = 0, this.diffusion = 0, this.sampleScale = 1, this.maximumTextureSize = 0, this.maximumViewportWidth = 0, this.maximumViewportHeight = 0, this.vertexCount = 0, this.vertexData = /* @__PURE__ */ new Float32Array(), this.sceneDiskVertexCount = 0, this.sceneDiskVertexData = /* @__PURE__ */ new Float32Array(), this.ringVertexCount = 0, this.ringVertexData = /* @__PURE__ */ new Float32Array(), this._ringCosine = null, this._ringSine = null, this.ringIndexCount = 0, this.ringIndexData = /* @__PURE__ */ new Uint32Array(), this._ringTopology = [], this._ringTopologyCount = 0, this._ringPreparedTopologyCount = 0, this._ringTopologyDirty = !1, this._ringIndexVersion = 0, this._ringUploadedIndexVersion = -1, this.triangleVertexCount = 0, this.triangleVertexData = /* @__PURE__ */ new Float32Array(), this.trailVertexCount = 0, this.trailVertexData = /* @__PURE__ */ new Float32Array(), this.sourceTarget = null, this.bloomSourceTarget = null, this.sceneOverlayTarget = null, this.levels = [], this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.sceneBackgroundSource = null, this.sceneBackgroundWidth = 0, this.sceneBackgroundHeight = 0, this.sceneBackgroundUploadRetryPending = !1, this.sceneBackgroundTexture = null, this.sceneBackgroundTarget = null, this.failedResizeSignature = null, this.idleFrameResourcesReleased = !1, this.programs = null, this.stats = {
			vertexCount: 0,
			sceneVertexCount: 0,
			sceneDiskVertexCount: 0,
			sceneRingVertexCount: 0,
			sceneTriangleVertexCount: 0,
			sceneTrailVertexCount: 0,
			diskVertexCount: 0,
			ringVertexCount: 0,
			triangleVertexCount: 0,
			trailVertexCount: 0,
			levelCount: 0,
			bloomPixels: 0
		};
	}
	get hasSceneBackground() {
		return this.sceneBackgroundSource !== null;
	}
	_hasRequiredTargets(e = {}) {
		return !!this.sourceTarget && (e.coverage === !1 || !!this.sceneOverlayTarget) && (e.bloom === !1 || this.levels.length > 0);
	}
	_hasTargetLayout(e, t, n, r, i, a = {}) {
		let o = (e, t, n) => e?.texture && (e.framebuffer || e.view) && e.width === t && e.height === n;
		if (!o(this.sourceTarget, e, t) || (a.coverage !== !1 || this.sceneOverlayTarget) && !o(this.sceneOverlayTarget, e, t) || this.bloomSourceTarget && !o(this.bloomSourceTarget, e, t) || this.gl && this.sceneBackgroundTexture && !o(this.sceneBackgroundTarget, e, t)) return !1;
		let s = 0, c = a.bloom !== !1 || this.levels.length > 0;
		for (let e = 0; c && e < i; e++) {
			let t = this.levels[e], a = e === i - 1;
			if (!t || t.width !== n || t.height !== r || !o(t.down, n, r) || !a && !o(t.up, n, r) || !this.gl && (!t.downUniform || !a && !t.upUniform)) return !1;
			if (s++, n === 1 && r === 1) break;
			n = Math.max(1, n >> 1), r = Math.max(1, r >> 1);
		}
		return this.levels.length === s;
	}
	beginFrame(e = {}) {
		this.vertexCount = 0, this.sceneDiskVertexCount = 0, this.ringVertexCount = 0, this.ringIndexCount = 0, this._ringTopologyCount = 0, this.triangleVertexCount = 0, this.trailVertexCount = 0, this.stats.vertexCount = 0, this.stats.diskVertexCount = 0, this.stats.ringVertexCount = 0, this.stats.triangleVertexCount = 0, this.stats.trailVertexCount = 0, e.preserveSceneStats !== !0 && (this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.stats.sceneVertexCount = 0, this.stats.sceneDiskVertexCount = 0, this.stats.sceneRingVertexCount = 0, this.stats.sceneTriangleVertexCount = 0, this.stats.sceneTrailVertexCount = 0);
	}
	_hasGeometry() {
		return this.vertexCount > 0 || this.sceneDiskVertexCount > 0 || this.ringVertexCount > 0 || this.triangleVertexCount > 0 || this.trailVertexCount > 0;
	}
	_ensureVertexCapacity(e) {
		let t = (this.vertexCount + e) * ns;
		if (t <= this.vertexData.length) return;
		let n = this.vertexData.length || ss * ns;
		for (; n < t;) n = Math.ceil(n * 1.5);
		let r = new Float32Array(n);
		r.set(this.vertexData.subarray(0, this.vertexCount * ns)), this.vertexData = r;
	}
	_appendVertex(e, t, n, r, i, a) {
		let o = this.vertexCount * ns;
		this.vertexData[o] = e, this.vertexData[o + 1] = t, this.vertexData[o + 2] = Math.max(0, n), this.vertexData[o + 3] = Math.max(0, r), this.vertexData[o + 4] = Math.max(0, i), this.vertexData[o + 5] = Q(a, 0, 1), this.vertexCount++;
	}
	_ensureSceneDiskVertexCapacity(e) {
		let t = (this.sceneDiskVertexCount + e) * rs;
		if (t <= this.sceneDiskVertexData.length) return;
		let n = this.sceneDiskVertexData.length || ss * rs;
		for (; n < t;) n = Math.ceil(n * 1.5);
		let r = new Float32Array(n);
		r.set(this.sceneDiskVertexData.subarray(0, this.sceneDiskVertexCount * rs)), this.sceneDiskVertexData = r;
	}
	_appendSceneDiskVertex(e, t, n, r, i, a, o, s) {
		let c = this.sceneDiskVertexCount * rs;
		this.sceneDiskVertexData[c] = e, this.sceneDiskVertexData[c + 1] = t, this.sceneDiskVertexData[c + 2] = n, this.sceneDiskVertexData[c + 3] = r, this.sceneDiskVertexData[c + 4] = Math.max(0, i), this.sceneDiskVertexData[c + 5] = Math.max(0, a), this.sceneDiskVertexData[c + 6] = Math.max(0, o), this.sceneDiskVertexData[c + 7] = Q(s, 0, 1), this.sceneDiskVertexCount++;
	}
	_ensureRingVertexCapacity(e) {
		let t = (this.ringVertexCount + e) * is;
		if (t <= this.ringVertexData.length) return;
		let n = this.ringVertexData.length || ss * is;
		for (; n < t;) n = Math.ceil(n * 1.5);
		let r = new Float32Array(n);
		r.set(this.ringVertexData.subarray(0, this.ringVertexCount * is)), this.ringVertexData = r;
	}
	_prepareRingIndices() {
		if (!this._ringTopologyDirty && this._ringPreparedTopologyCount === this._ringTopologyCount) return;
		if (this.ringIndexData.length < this.ringIndexCount) {
			let e = Math.max(1, this.ringIndexData.length);
			for (; e < this.ringIndexCount;) e = Math.ceil(e * 1.5);
			this.ringIndexData = new Uint32Array(e);
		}
		let e = 0;
		for (let t = 0; t < this._ringTopologyCount; t++) {
			let { bands: n, segments: r, base: i, template: a } = this._ringTopology[t];
			if (a) {
				for (let t of qo) this.ringIndexData[e++] = i + t;
				continue;
			}
			let o = r + 1;
			for (let t = 0; t < n; t++) for (let n = 0; n < r; n++) {
				let r = i + t * o + n, a = r + o;
				this.ringIndexData[e++] = r, this.ringIndexData[e++] = r + 1, this.ringIndexData[e++] = a + 1, this.ringIndexData[e++] = r, this.ringIndexData[e++] = a + 1, this.ringIndexData[e++] = a;
			}
		}
		this._ringTopology.length = this._ringTopologyCount, this._ringPreparedTopologyCount = this._ringTopologyCount, this._ringTopologyDirty = !1, this._ringIndexVersion++;
	}
	_appendRingVertex(e, t, n, r, i, a, o, s, c) {
		let l = this.ringVertexCount * is;
		this.ringVertexData[l] = e, this.ringVertexData[l + 1] = t, this.ringVertexData[l + 2] = n, this.ringVertexData[l + 3] = r, this.ringVertexData[l + 4] = Math.max(0, i), this.ringVertexData[l + 5] = Math.max(0, a), this.ringVertexData[l + 6] = Math.max(0, o), this.ringVertexData[l + 7] = Q(s, 0, 1), this.ringVertexData[l + 8] = Q(c, 0, 1), this.ringVertexCount++;
	}
	_ensureTriangleVertexCapacity(e) {
		let t = (this.triangleVertexCount + e) * as;
		if (t <= this.triangleVertexData.length) return;
		let n = this.triangleVertexData.length || ss * as;
		for (; n < t;) n = Math.ceil(n * 1.5);
		let r = new Float32Array(n);
		r.set(this.triangleVertexData.subarray(0, this.triangleVertexCount * as)), this.triangleVertexData = r;
	}
	_appendTriangleVertex(e, t, n, r, i, a, o, s, c = 0) {
		let l = this.triangleVertexCount * as;
		this.triangleVertexData[l] = e, this.triangleVertexData[l + 1] = t, this.triangleVertexData[l + 2] = n, this.triangleVertexData[l + 3] = r, this.triangleVertexData[l + 4] = Math.max(0, i), this.triangleVertexData[l + 5] = Math.max(0, a), this.triangleVertexData[l + 6] = Math.max(0, o), this.triangleVertexData[l + 7] = Q(s, 0, 1), this.triangleVertexData[l + 8] = Q(c, 0, 1), this.triangleVertexCount++;
	}
	_ensureTrailVertexCapacity(e) {
		let t = (this.trailVertexCount + e) * os;
		if (t <= this.trailVertexData.length) return;
		let n = this.trailVertexData.length || ss * os;
		for (; n < t;) n = Math.ceil(n * 1.5);
		let r = new Float32Array(n);
		r.set(this.trailVertexData.subarray(0, this.trailVertexCount * os)), this.trailVertexData = r;
	}
	_appendTrailVertex(e, t, n, r, i) {
		this._appendTrailVertexValues(e.x, e.y, t.u, t.v, n, r, i);
	}
	_appendTrailVertexValues(e, t, n, r, i, a, o) {
		let s = this.trailVertexCount * os;
		this.trailVertexData[s] = e, this.trailVertexData[s + 1] = t, this.trailVertexData[s + 2] = n, this.trailVertexData[s + 3] = r, this.trailVertexData[s + 4] = Math.max(0, i[0]), this.trailVertexData[s + 5] = Math.max(0, i[1]), this.trailVertexData[s + 6] = Math.max(0, i[2]), this.trailVertexData[s + 7] = Q(a, 0, 1), this.trailVertexData[s + 8] = Q(o, 0, 1), this.trailVertexCount++;
	}
	_appendRadialDisk(e, t, n, r, i, a) {
		let o = Q(Math.round(r), 24, 128), s = Math.PI * 2 / o, c = Math.cos(s), l = Math.sin(s), u = 0;
		for (let e = 0; e < us.length - 1; e++) {
			let t = n * us[e][0];
			u += t <= ls ? 3 : 6;
		}
		i(o * u);
		for (let r = 0; r < us.length - 1; r++) {
			let i = us[r], s = us[r + 1], u = n * i[0], d = n * s[0], f = 1, p = 0;
			for (let n = 0; n < o; n++) {
				let r = n === o - 1, m = r ? 1 : f * c - p * l, h = r ? 0 : p * c + f * l, g = e + f * u, _ = t + p * u, v = e + m * u, y = t + h * u, b = e + f * d, x = t + p * d, S = e + m * d, C = t + h * d;
				if (u <= ls) {
					a(e, t, i[1], i[2]), a(S, C, s[1], s[2]), a(b, x, s[1], s[2]), f = m, p = h;
					continue;
				}
				a(g, _, i[1], i[2]), a(v, y, i[1], i[2]), a(S, C, s[1], s[2]), a(g, _, i[1], i[2]), a(S, C, s[1], s[2]), a(b, x, s[1], s[2]), f = m, p = h;
			}
		}
	}
	addSolidDisk(e, t, n, r, i = 1, a = 48) {
		let o = r[0] * i, s = r[1] * i, c = r[2] * i;
		if (n <= 0 || Math.max(o, s, c) <= 0) return;
		let l = Q(Math.round(a), 16, 128), u = Math.PI * 2 / l;
		this._ensureVertexCapacity(l * 3);
		for (let r = 0; r < l; r++) {
			let a = r * u, l = (r + 1) * u;
			this._appendVertex(e, t, o, s, c, i), this._appendVertex(e + Math.cos(l) * n, t + Math.sin(l) * n, o, s, c, i), this._appendVertex(e + Math.cos(a) * n, t + Math.sin(a) * n, o, s, c, i);
		}
	}
	addDisk(e, t, n, r, i = 1, a = 64) {
		let o = r[0] * i, s = r[1] * i, c = r[2] * i;
		n <= 0 || Math.max(o, s, c) <= 0 || this._appendRadialDisk(e, t, n, a, (e) => this._ensureVertexCapacity(e), (e, t, n, r) => {
			this._appendVertex(e, t, o * r, s * r, c * r, i * n);
		});
	}
	addAlphaBlendDisk(e, t, n, r, i = 1, a = 1, o = 0, s = 64) {
		let c = r[0] * i, l = r[1] * i, u = r[2] * i, d = i * a;
		if (n <= 0 || Math.max(c, l, u) <= 0) return;
		let f = Number.isFinite(o) ? o : 0, p = Math.cos(f), m = Math.sin(f), h = (n, r, i, a) => {
			this._appendSceneDiskVertex(e + n * p - r * m, t + n * m + r * p, i, a, c, l, u, d);
		};
		this._ensureSceneDiskVertexCapacity(6), h(-n, -n, 0, 0), h(n, -n, 1, 0), h(n, n, 1, 1), h(-n, -n, 0, 0), h(n, n, 1, 1), h(-n, n, 0, 1);
	}
	addSceneDisk(e, t, n, r, i = 1, a = 1, o = 0, s = 64) {
		this.addAlphaBlendDisk(e, t, n, r, i, a, o, s);
	}
	addTriangle(e, t, n, r, i, a = 1, o = 0, s = 0) {
		let c = Number.isFinite(a) ? Q(a, 0, 1) : 0, l = Math.max(0, i?.[0] ?? 0), u = Math.max(0, i?.[1] ?? 0), d = Math.max(0, i?.[2] ?? 0);
		if (n <= 0 || c <= 0 || Math.max(l, u, d) <= 0) return;
		let f = Math.cos(r), p = Math.sin(r), m = n * .5, h = (n, r) => ({
			x: e + n * f - r * p,
			y: t + n * p + r * f
		}), g = h(-m, -m), _ = h(m, -m), v = h(m, m), y = h(-m, m), b = ct(o), x = +(b === 1), S = b === 1 ? 0 : 1;
		this._ensureTriangleVertexCapacity(6), this._appendTriangleVertex(g.x, g.y, 0, x, l, u, d, c, s), this._appendTriangleVertex(_.x, _.y, 1, x, l, u, d, c, s), this._appendTriangleVertex(v.x, v.y, 1, S, l, u, d, c, s), this._appendTriangleVertex(g.x, g.y, 0, x, l, u, d, c, s), this._appendTriangleVertex(v.x, v.y, 1, S, l, u, d, c, s), this._appendTriangleVertex(y.x, y.y, 0, S, l, u, d, c, s);
	}
	addTexturedTrailTriangle(e, t, n, r, i = 1, a = 1) {
		let o = Array.isArray(r?.[0]), s = o ? r[0] : r, c = o ? r[1] : r, l = o ? r[2] : r, u = Number.isFinite(i) ? Q(i, 0, 1) : 0, d = Array.isArray(a), f = d ? a[0] : a, p = d ? a[1] : a, m = d ? a[2] : a;
		u <= 0 || Math.max(f, p, m) <= 0 || (this._ensureTrailVertexCapacity(3), this._appendTrailVertex(e, e, s, u, f), this._appendTrailVertex(t, t, c, u, p), this._appendTrailVertex(n, n, l, u, m));
	}
	_addTrailMeshTriangle(e, t, n, r, i, a, o, s, c, l) {
		let u = Number.isFinite(l) ? Q(l, 0, 1) : 0;
		u <= 0 || Math.max(t.coverage, i.coverage, s.coverage) <= 0 || (this._ensureTrailVertexCapacity(3), this._appendTrailVertexValues(e.x, e.y, t.u, n, t.color, u, t.coverage), this._appendTrailVertexValues(r.x, r.y, i.u, a, i.color, u, i.coverage), this._appendTrailVertexValues(o.x, o.y, s.u, c, s.color, u, s.coverage));
	}
	addTrailTriangle(e, t, n, r, i = 1) {
		let a = Array.isArray(r?.[0]), o = a ? r[0] : r, s = a ? r[1] : r, c = a ? r[2] : r, l = o[0] * i, u = o[1] * i, d = o[2] * i, f = s[0] * i, p = s[1] * i, m = s[2] * i, h = c[0] * i, g = c[1] * i, _ = c[2] * i;
		Math.max(l, u, d, f, p, m, h, g, _) <= 0 || (this._ensureVertexCapacity(3), this._appendVertex(e.x, e.y, l, u, d, i), this._appendVertex(t.x, t.y, f, p, m, i), this._appendVertex(n.x, n.y, h, g, _, i));
	}
	addDissolveRing(e, t, n, r, i, a, o, s, c, l, u, d, f) {
		let p = s[0] * c, m = s[1] * c, h = s[2] * c;
		if (n <= 0 || r <= 0 || Math.max(p, m, h) <= 0) return;
		let g = Q(Math.round(a), 1, 32), _ = Q(Math.round(o), 32, 512), v = g === 1 && _ === 64, y = Math.max(0, n - r * .5), b = r / g, x = Q(c, 0, 1), S = Number.isFinite(l) ? Q(l, 0, 1) : 1, C = Number.isFinite(u) ? Q(u, 0, 1) : 0, w = (Number.isFinite(d) ? Q(d, 0, 1) : 1) - C, T = f >= 0 ? 1 : -1, E = this.ringVertexCount, D = this._ringTopologyCount++, O = this._ringTopology[D];
		if ((!O || O.bands !== g || O.segments !== _ || O.base !== E || O.template !== v) && (this._ringTopology[D] = {
			bands: g,
			segments: _,
			base: E,
			template: v
		}, this._ringTopologyDirty = !0), this.ringIndexCount += g * _ * 6, this._ensureRingVertexCapacity((g + 1) * (_ + 1)), v) {
			let n = Math.cos(i), a = Math.sin(i), o = Yo - Jo;
			for (let i = 0; i < Ko.length; i += 5) {
				let s = Ko[i], c = Ko[i + 1], l = (Ko[i + 3] - Jo) / o, u = (Ko[i + 4] - Jo) / o, d = u > .5 ? Xo : 1, f = (y + r * u) / d, g = (s * es + c * ts) * f, _ = (s * ts - c * es) * f;
				this._appendRingVertex(e + g * n - _ * a, t + g * a + _ * n, C + w * (T > 0 ? l : 1 - l), C + w * u, p, m, h, S, x);
			}
			return;
		}
		(!this._ringCosine || this._ringCosine.length < _ + 1) && (this._ringCosine = new Float64Array(_ + 1), this._ringSine = new Float64Array(_ + 1));
		let k = this._ringCosine, A = this._ringSine;
		for (let e = 0; e <= _; e++) {
			let t = i + e / _ * Math.PI * 2;
			k[e] = Math.cos(t), A[e] = Math.sin(t);
		}
		for (let n = 0; n <= g; n++) {
			let r = y + b * n, i = C + w * n / g;
			for (let n = 0; n <= _; n++) {
				let a = n / _, o = T > 0 ? a : 1 - a;
				this._appendRingVertex(e + k[n] * r, t + A[n] * r, C + w * o, i, p, m, h, S, x);
			}
		}
	}
	addRing(e, t, n, r, i, a, o, s, c, l) {
		if (r <= 0 || c <= 0) return;
		let u = Q(Math.round(a), 1, 32), d = Q(Math.round(o), 32, 512), f = Math.max(0, n - r * .5), p = r / u, m = s[0] * c, h = s[1] * c, g = s[2] * c, _ = Math.PI * 2 / d, v = Math.cos(_), y = Math.sin(_), b = Math.cos(i), x = Math.sin(i);
		this._ensureVertexCapacity(u * d * 6);
		for (let n = 0; n < u; n++) {
			let r = f + p * n, i = f + p * (n + 1), a = (n + .5) / u, o = b, s = x, _ = l(0, a);
			for (let n = 0; n < d; n++) {
				let u = l((n + 1) / d, a), f = n === d - 1, p = f ? b : o * v - s * y, S = f ? x : s * v + o * y;
				if (_ <= 0 && u <= 0) {
					o = p, s = S, _ = u;
					continue;
				}
				let C = m * _, w = h * _, T = g * _, E = m * u, D = h * u, O = g * u, k = e + o * r, A = t + s * r, j = e + p * r, M = t + S * r, ee = e + o * i, N = t + s * i, P = e + p * i, F = t + S * i;
				this._appendVertex(k, A, C, w, T, c * _), this._appendVertex(j, M, E, D, O, c * u), this._appendVertex(P, F, E, D, O, c * u), this._appendVertex(k, A, C, w, T, c * _), this._appendVertex(P, F, E, D, O, c * u), this._appendVertex(ee, N, C, w, T, c * _), o = p, s = S, _ = u;
			}
		}
	}
	addTrailSegment(e, t, n, r, i = 1, a = null, o = null, s = null, c = !1, l = !1) {
		let u = t.x - e.x, d = t.y - e.y, f = Math.hypot(u, d), p = r[0] * i, m = r[1] * i, h = r[2] * i;
		if (f <= 0 || n <= 0 || Math.max(p, m, h) <= 0) return;
		let g = Array.isArray(a) && a.length >= 2 ? a : [[0, 1], [1, 1]], _ = n * .5, v = {
			x: -d / f * _,
			y: u / f * _
		}, y = o ?? v, b = s ?? v;
		this._ensureVertexCapacity((g.length - 1) * 6 + (c ? 3 : 0) + (l ? 3 : 0));
		for (let n = 1; n < g.length; n++) {
			let r = g[n - 1], a = g[n], o = 1 - r[0] * 2, s = 1 - a[0] * 2, c = e.x + y.x * o, l = e.y + y.y * o, u = t.x + b.x * o, d = t.y + b.y * o, f = e.x + y.x * s, _ = e.y + y.y * s, v = t.x + b.x * s, x = t.y + b.y * s, S = p * r[1], C = m * r[1], w = h * r[1], T = p * a[1], E = m * a[1], D = h * a[1];
			this._appendVertex(c, l, S, C, w, i), this._appendVertex(u, d, S, C, w, i), this._appendVertex(v, x, T, E, D, i), this._appendVertex(c, l, S, C, w, i), this._appendVertex(v, x, T, E, D, i), this._appendVertex(f, _, T, E, D, i);
		}
		if (!c && !l) return;
		let x = u / f, S = d / f, C = g.reduce((e, [, t]) => Math.max(e, t), 0), w = p * C, T = m * C, E = h * C;
		c && (this._appendVertex(e.x + y.x, e.y + y.y, w, T, E, i), this._appendVertex(e.x - y.x, e.y - y.y, w, T, E, i), this._appendVertex(e.x - x * _, e.y - S * _, w, T, E, i)), l && (this._appendVertex(t.x + b.x, t.y + b.y, w, T, E, i), this._appendVertex(t.x + x * _, t.y + S * _, w, T, E, i), this._appendVertex(t.x - b.x, t.y - b.y, w, T, E, i));
	}
	_hasGeometryResources() {
		return this.vertexData.length > 0 || this.sceneDiskVertexData.length > 0 || this.ringVertexData.length > 0 || this.triangleVertexData.length > 0 || this.trailVertexData.length > 0 || this.ringIndexData.length > 0;
	}
	_releaseGeometry() {
		this.beginFrame(), this.vertexData = /* @__PURE__ */ new Float32Array(), this.sceneDiskVertexData = /* @__PURE__ */ new Float32Array(), this.ringVertexData = /* @__PURE__ */ new Float32Array(), this.triangleVertexData = /* @__PURE__ */ new Float32Array(), this.trailVertexData = /* @__PURE__ */ new Float32Array(), this._releaseRingScratch();
	}
	_releaseRingScratch() {
		this._ringCosine = null, this._ringSine = null, this.ringIndexData = /* @__PURE__ */ new Uint32Array(), this.ringIndexCount = 0, this._ringTopology = [], this._ringTopologyCount = 0, this._ringPreparedTopologyCount = 0, this._ringTopologyDirty = !1, this._ringIndexVersion = 0, this._ringUploadedIndexVersion = -1;
	}
};
function fs(e, t, n, r) {
	let i = Q(n, .1, .75), a = Math.max(1, Math.floor(e * i), Math.floor(t * i)), o = Math.log2(a) + Math.min(Math.max(0, r), 10) - 10;
	return {
		levelCount: Q(Math.floor(o), 1, cs),
		sampleScale: .5 + o - Math.floor(o)
	};
}
//#endregion
//#region src/webgl2-effect.js
var ps = 6, ms = 8, hs = 9, gs = 9, _s = 9, vs = "#version 300 es\nprecision highp float;\n\nlayout(location = 0) in vec2 a_position;\nlayout(location = 1) in vec3 a_color;\nlayout(location = 2) in float a_coverage;\n\nuniform vec2 u_displaySize;\n\nout vec3 v_color;\nout float v_coverage;\n\nvoid main()\n{\n  vec2 normalized = a_position / u_displaySize;\n  gl_Position = vec4(\n    normalized.x * 2.0 - 1.0,\n    1.0 - normalized.y * 2.0,\n    0.0,\n    1.0\n  );\n  v_color = a_color;\n  v_coverage = a_coverage;\n}\n", ys = "#version 300 es\nprecision highp float;\n\nin vec3 v_color;\nin float v_coverage;\nuniform bool u_transparentOverlay;\nout vec4 outColor;\n\nvoid main()\n{\n  float coverage = u_transparentOverlay\n    ? clamp(v_coverage, 0.0, 1.0)\n    : 1.0;\n\n  outColor = vec4(max(v_color, vec3(0.0)), coverage);\n}\n", bs = "#version 300 es\nprecision highp float;\n\nout vec2 v_uv;\n\nvoid main()\n{\n  vec2 positions[3] = vec2[](\n    vec2(-1.0, -1.0),\n    vec2(3.0, -1.0),\n    vec2(-1.0, 3.0)\n  );\n  vec2 position = positions[gl_VertexID];\n\n  gl_Position = vec4(position, 0.0, 1.0);\n  v_uv = position * 0.5 + 0.5;\n}\n", xs = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_source;\nuniform vec2 u_sourceTexel;\nuniform float u_threshold;\nuniform float u_softKnee;\nuniform float u_clampMax;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nvec3 thresholdColor(vec3 color, out float transportEnergy)\n{\n  float clampMax = min(max(u_clampMax, 0.0), 65504.0);\n\n  color = min(color, vec3(clampMax));\n  float brightness = max(max(color.r, color.g), color.b);\n\n  if (brightness <= 0.0)\n  {\n    transportEnergy = 0.0;\n    return vec3(0.0);\n  }\n\n  float threshold = max(0.0, u_threshold);\n  // BaGameBloomRendererFeature 的序列化范围是 0..1，并无条件加 epsilon。\n  float knee = threshold * clamp(u_softKnee, 0.0, 1.0) + 0.00001;\n  float soft = brightness - threshold + knee;\n\n  soft = clamp(soft, 0.0, knee * 2.0);\n  soft = soft * soft / (knee * 4.0);\n\n  float contribution = max(max(brightness - threshold, soft), 0.0);\n\n  // contribution 等于 Bright Pass 的最大通道。作为独立标量经过相同的\n  // 正权重 Bloom 核后，它始终是三个 RGB 通道的上界。\n  transportEnergy = contribution;\n  return color * contribution / max(brightness, 0.0001);\n}\n\nvoid main()\n{\n  vec4 sampleSum =\n    texture(u_source, v_uv + u_sourceTexel * vec2(-1.0, -1.0)) +\n    texture(u_source, v_uv + u_sourceTexel * vec2(1.0, -1.0)) +\n    texture(u_source, v_uv + u_sourceTexel * vec2(-1.0, 1.0)) +\n    texture(u_source, v_uv + u_sourceTexel * vec2(1.0, 1.0));\n  vec4 filtered = sampleSum * 0.25;\n  float transportEnergy = 0.0;\n  vec3 brightPass = thresholdColor(filtered.rgb, transportEnergy);\n\n  // sourceTarget.a 仍保留清晰 Scene Coverage；Bloom RT 的 Alpha 从\n  // Prefilter 开始仅传输 Bright Pass 上界，不从最终 RGB 反推。\n  outColor = vec4(brightPass, transportEnergy);\n}\n", Ss = "#version 300 es\nprecision highp float;\n\nin vec3 v_color;\nin float v_coverage;\nuniform bool u_transparentOverlay;\nout vec4 outColor;\n\nvoid main()\n{\n  // Scene 模式保留 Unity 固定 A=1；透明覆盖层单独保存粒子 Coverage。\n  float alpha = u_transparentOverlay\n    ? clamp(v_coverage, 0.0, 1.0)\n    : 1.0;\n\n  outColor = vec4(max(v_color, vec3(0.0)), alpha);\n}\n", Cs = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_background;\nuniform vec2 u_uvScale;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nvoid main()\n{\n  vec2 uv = (v_uv - 0.5) * u_uvScale + 0.5;\n\n  // DOM 栅格源统一按左上原点上传；Shader 翻转也覆盖忽略 UNPACK 的 ImageBitmap。\n  uv.y = 1.0 - uv.y;\n  // SRGB8_ALPHA8 采样会自动解码到线性空间，和 Unity 相机颜色 RT 一致。\n  outColor = vec4(texture(u_background, uv).rgb, 1.0);\n}\n", ws = "#version 300 es\nprecision highp float;\n\nlayout(location = 0) in vec2 a_position;\nlayout(location = 1) in vec2 a_uv;\nlayout(location = 2) in vec3 a_materialColor;\nlayout(location = 3) in float a_particleAlpha;\nlayout(location = 4) in float a_coverageFactor;\n\nuniform vec2 u_displaySize;\n\nout vec2 v_uv;\nout vec3 v_materialColor;\nout float v_particleAlpha;\nout float v_coverageFactor;\n\nvoid main()\n{\n  vec2 normalized = a_position / u_displaySize;\n  gl_Position = vec4(\n    normalized.x * 2.0 - 1.0,\n    1.0 - normalized.y * 2.0,\n    0.0,\n    1.0\n  );\n  v_uv = a_uv;\n  v_materialColor = a_materialColor;\n  v_particleAlpha = a_particleAlpha;\n  v_coverageFactor = a_coverageFactor;\n}\n", Ts = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_texture;\nuniform bool u_transparentOverlay;\nuniform bool u_alphaModulatesEmission;\nuniform bool u_antialiasGeometryCoverage;\nuniform bool u_roundTriangle;\n\nin vec2 v_uv;\nin vec3 v_materialColor;\nin float v_particleAlpha;\nin float v_coverageFactor;\n\nout vec4 outColor;\n\nfloat sdTriangle(vec2 point)\n{\n  const vec2 vertices[3] = vec2[](\n    vec2(-0.9609375, -0.7265625),\n    vec2(0.9609375, -0.7265625),\n    vec2(0.0, 0.9140625)\n  );\n  float minimumSquaredDistance = 1.0e20;\n  bool inside = true;\n\n  for (int index = 0; index < 3; index++)\n  {\n    vec2 start = vertices[index];\n    vec2 end = vertices[(index + 1) % 3];\n    vec2 edge = end - start;\n    vec2 offset = point - start;\n    float progress = clamp(\n      dot(offset, edge) / max(dot(edge, edge), 1.0e-20),\n      0.0,\n      1.0\n    );\n    vec2 nearest = offset - edge * progress;\n\n    minimumSquaredDistance = min(\n      minimumSquaredDistance,\n      dot(nearest, nearest)\n    );\n    inside = inside && edge.x * offset.y - edge.y * offset.x >= 0.0;\n  }\n\n  return sqrt(minimumSquaredDistance) * (inside ? -1.0 : 1.0);\n}\n\nfloat sdRoundedTriangle(vec2 point, float roundness)\n{\n  if (roundness >= 1.0)\n  {\n    return length(point) - 1.0;\n  }\n\n  float triangleScale = max(1.0 - roundness, 0.000001);\n\n  // 缩小真实图集三角与圆盘的 Minkowski 和只磨圆角，仍保留直边。\n  return sdTriangle(point / triangleScale) *\n    triangleScale - roundness;\n}\n\nvoid main()\n{\n  float roundness = u_roundTriangle\n    ? clamp(v_coverageFactor, 0.0, 1.0)\n    : 0.0;\n  vec2 sampleUv = v_uv;\n\n  if (u_roundTriangle)\n  {\n    sampleUv = (v_uv * 2.0 - 1.0) /\n      (1.0 + 1.16465 * roundness) * 0.5 + 0.5;\n  }\n\n  vec4 sampleColor = texture(u_texture, sampleUv);\n  float particleAlpha = clamp(v_particleAlpha, 0.0, 1.0);\n  float geometryCoverage = 1.0;\n  vec2 point = v_uv * 2.0 - 1.0;\n  float distance = sdRoundedTriangle(point, roundness);\n  float footprint = max(fwidth(distance), 0.000001);\n  float roundedCoverage = 1.0 - smoothstep(\n    -footprint,\n    footprint,\n    distance\n  );\n\n  if (u_roundTriangle && roundness > 0.0)\n  {\n    float textureSupport = clamp(sampleColor.a, 0.0, 1.0);\n    vec3 supportedRgb = mix(vec3(1.0), sampleColor.rgb, textureSupport);\n    vec3 shapeRgb = mix(supportedRgb, vec3(1.0), roundness);\n\n    // 正数圆角只有一条 Coverage 边界；RGB 在透明区向材质色外推，\n    // 再随比例淡化纹理细节，避免形成“圆里套三角”的暗边。\n    sampleColor = vec4(shapeRgb, roundedCoverage);\n  }\n\n  if (u_transparentOverlay && u_antialiasGeometryCoverage)\n  {\n    float edgeDistance = min(v_uv.y, 1.0 - v_uv.y);\n    float aaFootprint = max(fwidth(v_uv.y) * 1.15, 0.08);\n\n    geometryCoverage = smoothstep(0.0, aaFootprint, edgeDistance);\n  }\n\n  float coverageFactor = u_roundTriangle\n    ? 1.0\n    : clamp(v_coverageFactor, 0.0, 1.0);\n  float coverage = sampleColor.a * particleAlpha *\n    coverageFactor * geometryCoverage;\n  // sRGB 纹理采样会自动把 RGB 解码到线性空间。\n  vec3 emission = sampleColor.rgb *\n    max(v_materialColor, vec3(0.0)) *\n    (u_alphaModulatesEmission ? coverage : particleAlpha * geometryCoverage);\n  float outputAlpha = u_transparentOverlay ? coverage : 1.0;\n\n  outColor = vec4(emission, outputAlpha);\n}\n", Es = "#version 300 es\nprecision highp float;\n\nlayout(location = 0) in vec2 a_position;\nlayout(location = 1) in vec2 a_uv;\nlayout(location = 2) in vec3 a_materialColor;\nlayout(location = 3) in float a_particleAlpha;\n\nuniform vec2 u_displaySize;\n\nout vec2 v_uv;\nout vec3 v_materialColor;\nout float v_particleAlpha;\n\nvoid main()\n{\n  vec2 normalized = a_position / u_displaySize;\n  gl_Position = vec4(\n    normalized.x * 2.0 - 1.0,\n    1.0 - normalized.y * 2.0,\n    0.0,\n    1.0\n  );\n  v_uv = a_uv;\n  v_materialColor = a_materialColor;\n  v_particleAlpha = a_particleAlpha;\n}\n", Ds = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_texture;\nuniform float u_emissionScale;\n\nin vec2 v_uv;\nin vec3 v_materialColor;\nin float v_particleAlpha;\nout vec4 outColor;\n\nvoid main()\n{\n  vec4 sampleColor = texture(u_texture, v_uv);\n  // Cross2 的 _RGBRGBA=0 读取线性 R 作为透明度，原图 A 恒为 1。\n  float shape = clamp(sampleColor.r, 0.0, 1.0);\n  vec3 color = sampleColor.rgb *\n    max(v_materialColor, vec3(0.0)) * shape *\n    max(u_emissionScale, 0.0);\n  float alpha = shape * clamp(v_particleAlpha, 0.0, 1.0) * 0.52;\n\n  outColor = vec4(\n    color,\n    clamp(alpha, 0.0, 1.0)\n  );\n}\n", Os = "#version 300 es\nprecision highp float;\n\nlayout(location = 0) in vec2 a_position;\nlayout(location = 1) in vec2 a_uv;\nlayout(location = 2) in vec3 a_materialColor;\nlayout(location = 3) in float a_dissolveThreshold;\nlayout(location = 4) in float a_coverageOpacity;\n\nuniform vec2 u_displaySize;\n\nout vec2 v_uv;\nout vec3 v_materialColor;\nout float v_dissolveThreshold;\nout float v_coverageOpacity;\n\nvoid main()\n{\n  vec2 normalized = a_position / u_displaySize;\n  gl_Position = vec4(\n    normalized.x * 2.0 - 1.0,\n    1.0 - normalized.y * 2.0,\n    0.0,\n    1.0\n  );\n  v_uv = a_uv;\n  v_materialColor = a_materialColor;\n  v_dissolveThreshold = a_dissolveThreshold;\n  v_coverageOpacity = a_coverageOpacity;\n}\n", ks = "#version 300 es\nprecision highp float;\n\nin vec2 v_uv;\nin vec3 v_materialColor;\nin float v_dissolveThreshold;\nin float v_coverageOpacity;\n\nuniform sampler2D u_texture;\nuniform bool u_transparentOverlay;\nuniform float u_emissionScale;\n\nout vec4 outColor;\n\nvoid main()\n{\n  // Unity 在片元阶段以 Bilinear + Clamp 采样 Ring3，而不是插值顶点 Alpha。\n  float textureAlpha = texture(u_texture, v_uv).r;\n\n  // Unity clip(alpha - threshold) 是硬裁剪，通过的片元保留原纹理 Alpha。\n  float dissolveDelta = textureAlpha - v_dissolveThreshold;\n  float dissolveWidth = max(fwidth(dissolveDelta) * 0.75, 0.002);\n  float dissolveEdge = smoothstep(-dissolveWidth, dissolveWidth, dissolveDelta);\n  if (dissolveEdge <= 0.0001)\n  {\n    discard;\n  }\n\n  textureAlpha = clamp(textureAlpha, 0.0, 1.0) * dissolveEdge;\n  vec3 materialColor = max(v_materialColor, vec3(0.0)) *\n    max(u_emissionScale, 0.0);\n\n  if (u_transparentOverlay)\n  {\n    // RGB 预乘纹理 Alpha 后改用 One/One，结果与 Unity SrcAlpha/One 相同。\n    outColor = vec4(\n      materialColor * textureAlpha,\n      textureAlpha * clamp(v_coverageOpacity, 0.0, 1.0)\n    );\n    return;\n  }\n\n  outColor = vec4(materialColor, textureAlpha);\n}\n", As = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_source;\nuniform vec2 u_sourceTexel;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nvoid main()\n{\n  vec4 sampleSum =\n    texture(u_source, v_uv + u_sourceTexel * vec2(-1.0, -1.0)) +\n    texture(u_source, v_uv + u_sourceTexel * vec2(1.0, -1.0)) +\n    texture(u_source, v_uv + u_sourceTexel * vec2(-1.0, 1.0)) +\n    texture(u_source, v_uv + u_sourceTexel * vec2(1.0, 1.0));\n  vec4 filtered = sampleSum * 0.25;\n\n  // Alpha 是 HDR 传输上界，必须与 RGB 使用同一线性核且保留大于 1 的值。\n  outColor = filtered;\n}\n", js = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_scene;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nvoid main()\n{\n  vec4 scene = texture(u_scene, v_uv);\n  float coverage = clamp(scene.a, 0.0, 1.0);\n  float capacity = coverage <= 0.04045\n    ? coverage / 12.92\n    : pow((coverage + 0.055) / 1.055, 2.4);\n  float maximumEnergy = max(max(scene.r, scene.g), scene.b);\n  float scale = min(1.0, capacity / max(maximumEnergy, 0.000001));\n\n  // 只把清晰 Scene 收敛到 authored Coverage 的预乘容量；原 HDR Scene\n  // 仍保留在 sourceTarget，供 Bloom Prefilter 与已知背景精确合成使用。\n  outColor = vec4(scene.rgb * scale, coverage);\n}\n", Ms = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_accumulatedCoarse;\nuniform sampler2D u_currentFine;\nuniform vec2 u_accumulatedCoarseTexel;\nuniform float u_sampleScale;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nvec4 sampleBox(sampler2D source, vec2 uv, vec2 offset)\n{\n  return (\n    texture(source, uv + vec2(-offset.x, -offset.y)) +\n    texture(source, uv + vec2(offset.x, -offset.y)) +\n    texture(source, uv + vec2(-offset.x, offset.y)) +\n    texture(source, uv + vec2(offset.x, offset.y))\n  ) * 0.25;\n}\n\nvoid main()\n{\n  vec2 offset = u_accumulatedCoarseTexel * (u_sampleScale * 0.5);\n  vec4 accumulatedCoarse = sampleBox(u_accumulatedCoarse, v_uv, offset);\n  vec4 currentFine = texture(u_currentFine, v_uv);\n\n  // Unity 对 lastMip（累计粗级）继续扩散，再单点加当前细级。\n  // RGB 与传输上界必须走完全相同的加法链，避免透明合成改变光晕轮廓。\n  outColor = accumulatedCoarse + currentFine;\n}\n", Ns = "#version 300 es\nprecision highp float;\n\nuniform sampler2D u_scene;\nuniform sampler2D u_sceneEnergy;\nuniform sampler2D u_bloom;\nuniform sampler2D u_background;\nuniform vec2 u_bloomTexel;\nuniform float u_sampleScale;\nuniform float u_intensity;\nuniform float u_overlayAlphaLimit;\nuniform float u_opacity;\nuniform bool u_hasScene;\nuniform bool u_hasBackground;\nuniform bool u_transparentOverlay;\nuniform bool u_visualMaxAlpha;\nuniform bool u_brightUnknownBackground;\nuniform bool u_hostAdditive;\n\nin vec2 v_uv;\nout vec4 outColor;\n\nfloat linearToSrgb(float value)\n{\n  float linear = clamp(value, 0.0, 1.0);\n\n  if (linear <= 0.0031308)\n  {\n    return linear * 12.92;\n  }\n\n  return 1.055 * pow(linear, 1.0 / 2.4) - 0.055;\n}\n\nfloat solveOverlayAlpha(float background, float target)\n{\n  if (target > background)\n  {\n    return (target - background) / max(1.0 - background, 0.000001);\n  }\n\n  if (target < background)\n  {\n    return (background - target) / max(background, 0.000001);\n  }\n\n  return 0.0;\n}\n\nvoid main()\n{\n  vec2 offset = u_bloomTexel * (u_sampleScale * 0.5);\n  vec4 bloom =\n    texture(u_bloom, v_uv + vec2(-offset.x, -offset.y)) +\n    texture(u_bloom, v_uv + vec2(offset.x, -offset.y)) +\n    texture(u_bloom, v_uv + vec2(-offset.x, offset.y)) +\n    texture(u_bloom, v_uv + vec2(offset.x, offset.y));\n  vec4 scene = u_hasScene\n    ? texture(u_scene, v_uv)\n    : vec4(0.0);\n  vec4 sceneEnergy = u_hasScene\n    ? texture(u_sceneEnergy, v_uv)\n    : vec4(0.0);\n  vec4 filteredBloom = bloom * 0.25;\n  vec3 sceneLinear = scene.rgb;\n\n  if (u_transparentOverlay && u_visualMaxAlpha && !u_hostAdditive && u_hasScene)\n  {\n    // visual-max 要恢复 v1.2.15 的颜色保留，必须读取未提前按 Coverage\n    // 收敛的清晰发射；sceneOverlay 只供默认 Coverage 合同使用。\n    sceneLinear = sceneEnergy.rgb;\n  }\n\n  vec3 baseLinear = (u_transparentOverlay && !u_hostAdditive && u_hasScene ? max(sceneEnergy.rgb, vec3(0.0)) : max(sceneLinear, vec3(0.0))) * 1.22;\n  vec3 linear = baseLinear +\n    max(filteredBloom.rgb, vec3(0.0)) * max(0.0, u_intensity);\n  float maxC = max(max(linear.r, linear.g), linear.b);\n  vec3 toneMapped = maxC > 1.0 ? linear * ((1.0 + 0.42 * log(1.0 + (maxC - 1.0))) / maxC) : linear;\n  vec3 srgb = vec3(\n    linearToSrgb(toneMapped.r),\n    linearToSrgb(toneMapped.g),\n    linearToSrgb(toneMapped.b)\n  );\n\n  if (u_hasBackground)\n  {\n    vec3 backgroundLinear = texture(u_background, v_uv).rgb;\n    vec3 backgroundSrgb = vec3(\n      linearToSrgb(backgroundLinear.r),\n      linearToSrgb(backgroundLinear.g),\n      linearToSrgb(backgroundLinear.b)\n    );\n    vec3 difference = abs(srgb - backgroundSrgb);\n\n    if (max(max(difference.r, difference.g), difference.b) <= 0.00001)\n    {\n      outColor = vec4(0.0);\n      return;\n    }\n\n    // 求满足 target = premultiplied + background * (1 - alpha) 的最小\n    // source-over Alpha；这样 DOM 背景保持可交互，同时逐像素等于 Unity 输出。\n    vec3 channelAlpha = vec3(\n      solveOverlayAlpha(backgroundSrgb.r, srgb.r),\n      solveOverlayAlpha(backgroundSrgb.g, srgb.g),\n      solveOverlayAlpha(backgroundSrgb.b, srgb.b)\n    );\n    float overlayAlpha = clamp(\n      max(max(channelAlpha.r, channelAlpha.g), channelAlpha.b),\n      0.0,\n      1.0\n    );\n    vec3 premultiplied = srgb - backgroundSrgb * (1.0 - overlayAlpha);\n\n    outColor = vec4(\n      clamp(premultiplied, vec3(0.0), vec3(overlayAlpha)),\n      overlayAlpha\n    );\n    return;\n  }\n\n  if (u_transparentOverlay)\n  {\n    float sceneCoverage = u_hasScene\n      ? clamp(scene.a, 0.0, 1.0)\n      : 0.0;\n    float bloomTransportAlpha = clamp(linearToSrgb(\n      max(0.0, filteredBloom.a) * max(0.0, u_intensity)\n    ) * 0.85, 0.0, 1.0);\n    float requestedAlpha = clamp(sceneCoverage + bloomTransportAlpha * (1.0 - sceneCoverage), 0.0, 1.0);\n    // Canvas lighter 与默认帧缓冲都会先把累计 Alpha 饱和到 1。Bloom\n    // 强度较高时 requestedAlpha 可大于 1；继续用未饱和值归一化会在\n    // 预乘容量已经充足时额外压暗 RGB，并与 Canvas 回退产生跳变。\n    float transportCapacity = min(requestedAlpha, 1.0);\n\n    if (u_hostAdditive)\n    {\n      // CSS/原生宿主使用 One/One 加色时不会以源 Alpha 衰减背景。Alpha\n      // 仅承担浏览器预乘传输，至少覆盖 RGB，不能再反向限制发射能量。\n      float maximumSrgb = max(max(srgb.r, srgb.g), srgb.b);\n      float transportAlpha = clamp(\n        max(maximumSrgb, transportCapacity),\n        0.0,\n        1.0\n      );\n\n      if (transportAlpha <= 0.00001)\n      {\n        outColor = vec4(0.0);\n        return;\n      }\n\n      outColor = vec4(srgb, transportAlpha);\n      return;\n    }\n\n    float alpha = min(\n      transportCapacity,\n      clamp(u_overlayAlphaLimit, 0.0, 1.0)\n    );\n\n    if (alpha <= 0.00001)\n    {\n      outColor = vec4(0.0);\n      return;\n    }\n\n    // 默认合同按独立传输和收敛；visual-max 只在最后一步读取 maxRGB\n    // 约束预乘容量，不能用颜色反向生成 Coverage Alpha。\n    float maximumSrgb = max(max(srgb.r, srgb.g), srgb.b);\n    float capacityScale = min(1.0, alpha / max(maximumSrgb, 0.000001));\n\n    vec3 premultiplied = srgb * capacityScale;\n\n    if (u_brightUnknownBackground)\n    {\n      float safeOpacity = max(u_opacity, 0.000001);\n      float normalizedCoverage = clamp(alpha / safeOpacity, 0.0, 1.0);\n      float maximumPremultiplied = max(\n        max(premultiplied.r, premultiplied.g),\n        premultiplied.b\n      );\n      float normalizedEnergy = maximumPremultiplied / safeOpacity;\n      float energyRatio = normalizedEnergy /\n        max(normalizedCoverage, 0.000001);\n      float gate = smoothstep(0.25, 0.75, energyRatio) *\n        smoothstep(0.03125, 0.25, normalizedEnergy);\n\n      // 聚合后只混合一次；峰值不增加，蓝青核心不会再坍缩成纯白。\n      premultiplied = mix(\n        premultiplied,\n        vec3(maximumPremultiplied),\n        0.35 * gate\n      );\n    }\n\n    outColor = vec4(premultiplied, alpha);\n    return;\n  }\n\n  float maximumSrgb = max(max(srgb.r, srgb.g), srgb.b);\n  // Bloom 会扩散到 Cross2 Coverage 之外。无场景背景可用于精确反解时，\n  // Alpha 至少要覆盖发光 RGB，避免透明桌面合成出现非法的 RGB > Alpha。\n  float alpha = u_hasScene\n    ? max(clamp(scene.a, 0.0, 1.0), maximumSrgb)\n    : maximumSrgb;\n\n  if (maximumSrgb <= 0.00001 && alpha <= 0.00001)\n  {\n    outColor = vec4(0.0);\n    return;\n  }\n\n  // WebGL Canvas 以预乘 Alpha 交给页面合成器。\n  outColor = vec4(srgb, alpha);\n}\n";
function Ps(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
function Fs(e) {
	if (!e) return null;
	let t, n;
	try {
		t = e.naturalWidth ?? e.videoWidth ?? e.displayWidth ?? e.width, n = e.naturalHeight ?? e.videoHeight ?? e.displayHeight ?? e.height;
	} catch {
		return null;
	}
	return !Number.isFinite(t) || !Number.isFinite(n) || t <= 0 || n <= 0 ? null : {
		width: t,
		height: n
	};
}
function Is(e, t, n) {
	let r = e.createShader(t);
	if (!r) throw Error("WebGL2 无法创建 Shader");
	if (e.shaderSource(r, n), e.compileShader(r), !e.getShaderParameter(r, e.COMPILE_STATUS)) {
		let t = e.getShaderInfoLog(r) || "未知 Shader 编译错误";
		throw e.deleteShader(r), Error(t);
	}
	return r;
}
function Ls(e, t, n) {
	let r = null, i = null, a = null;
	try {
		if (r = Is(e, e.VERTEX_SHADER, t), i = Is(e, e.FRAGMENT_SHADER, n), a = e.createProgram(), !a) throw Error("WebGL2 无法创建 Program");
		if (e.attachShader(a, r), e.attachShader(a, i), e.linkProgram(a), !e.getProgramParameter(a, e.LINK_STATUS)) throw Error(e.getProgramInfoLog(a) || "未知 Program 链接错误");
		return a;
	} catch (t) {
		throw e.deleteProgram(a), t;
	} finally {
		e.deleteShader(r), e.deleteShader(i);
	}
}
function $(e, t) {
	t && (e.deleteFramebuffer(t.framebuffer), e.deleteTexture(t.texture));
}
var Rs = class extends ds {
	constructor(e, t = {}) {
		super(e), this.uniformLocations = /* @__PURE__ */ new Map(), this.emissionBuffer = null, this.emissionVao = null, this.sceneDiskBuffer = null, this.sceneDiskVao = null, this.ringBuffer = null, this.ringIndexBuffer = null, this.ringVao = null, this.ringTexture = null, this.triangleBuffer = null, this.triangleVao = null, this.trailBuffer = null, this.trailVao = null, this.triangleTexture = null, this.triangleOverlayTexture = null, this.trailTexture = null, this.circleTexture = null, this.transparentBloomTexture = null, this.fullscreenVao = null, this._onContextLost = this._handleContextLost.bind(this), this._onContextRestored = this._handleContextRestored.bind(this), t.initialize !== !1 && (this.canvas?.addEventListener?.("webglcontextlost", this._onContextLost), this.canvas?.addEventListener?.("webglcontextrestored", this._onContextRestored), this._initialize());
	}
	_initialize() {
		this.uniformLocations?.clear();
		try {
			let e = this.canvas?.getContext?.("webgl2", {
				alpha: !0,
				antialias: !1,
				depth: !1,
				stencil: !1,
				premultipliedAlpha: !0,
				preserveDrawingBuffer: !1,
				powerPreference: "high-performance"
			});
			if (!e || !e.getExtension("EXT_color_buffer_float")) {
				this.available = !1;
				return;
			}
			this.gl = e, this.maximumTextureSize = e.getParameter(e.MAX_TEXTURE_SIZE);
			let t = e.getParameter(e.MAX_VIEWPORT_DIMS);
			if (this.maximumViewportWidth = t?.[0] ?? this.maximumTextureSize, this.maximumViewportHeight = t?.[1] ?? this.maximumTextureSize, this.maximumTextureSize <= 0 || this.maximumViewportWidth <= 0 || this.maximumViewportHeight <= 0) throw Error("WebGL2 无法查询纹理或视口尺寸上限");
			if (this.programs = {}, this.programs.emission = Ls(e, vs, ys), this.programs.scene = this.sceneEnabled ? Ls(e, vs, Ss) : null, this.programs.sceneDisk = Ls(e, Es, Ds), this.programs.dissolveRing = Ls(e, Os, ks), this.programs.triangle = Ls(e, ws, Ts), this.programs.sceneBackground = Ls(e, bs, Cs), this.programs.sceneOverlay = Ls(e, bs, js), this.programs.prefilter = Ls(e, bs, xs), this.programs.downsample = Ls(e, bs, As), this.programs.upsample = Ls(e, bs, Ms), this.programs.final = Ls(e, bs, Ns), this.emissionBuffer = e.createBuffer(), this.emissionVao = e.createVertexArray(), this.sceneDiskBuffer = e.createBuffer(), this.sceneDiskVao = e.createVertexArray(), this.ringBuffer = e.createBuffer(), this.ringIndexBuffer = e.createBuffer(), this.ringVao = e.createVertexArray(), this.ringTexture = e.createTexture(), this.triangleBuffer = e.createBuffer(), this.triangleVao = e.createVertexArray(), this.trailBuffer = e.createBuffer(), this.trailVao = e.createVertexArray(), this.triangleTexture = e.createTexture(), this.triangleOverlayTexture = e.createTexture(), this.trailTexture = e.createTexture(), this.circleTexture = e.createTexture(), this.fullscreenVao = e.createVertexArray(), !this.emissionBuffer || !this.emissionVao || !this.fullscreenVao || !this.sceneDiskBuffer || !this.sceneDiskVao || !this.ringBuffer || !this.ringIndexBuffer || !this.ringVao || !this.ringTexture || !this.triangleBuffer || !this.triangleVao || !this.trailBuffer || !this.trailVao || !this.triangleTexture || !this.triangleOverlayTexture || !this.trailTexture || !this.circleTexture) throw Error("WebGL2 无法创建几何缓冲");
			e.bindVertexArray(this.emissionVao), e.bindBuffer(e.ARRAY_BUFFER, this.emissionBuffer);
			let n = ps * Float32Array.BYTES_PER_ELEMENT;
			e.enableVertexAttribArray(0), e.vertexAttribPointer(0, 2, e.FLOAT, !1, n, 0), e.enableVertexAttribArray(1), e.vertexAttribPointer(1, 3, e.FLOAT, !1, n, 2 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(2), e.vertexAttribPointer(2, 1, e.FLOAT, !1, n, 5 * Float32Array.BYTES_PER_ELEMENT), e.bindVertexArray(null), e.bindBuffer(e.ARRAY_BUFFER, null);
			{
				e.bindVertexArray(this.sceneDiskVao), e.bindBuffer(e.ARRAY_BUFFER, this.sceneDiskBuffer);
				let t = ms * Float32Array.BYTES_PER_ELEMENT;
				e.enableVertexAttribArray(0), e.vertexAttribPointer(0, 2, e.FLOAT, !1, t, 0), e.enableVertexAttribArray(1), e.vertexAttribPointer(1, 2, e.FLOAT, !1, t, 2 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(2), e.vertexAttribPointer(2, 3, e.FLOAT, !1, t, 4 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(3), e.vertexAttribPointer(3, 1, e.FLOAT, !1, t, 7 * Float32Array.BYTES_PER_ELEMENT), e.bindVertexArray(this.ringVao), e.bindBuffer(e.ARRAY_BUFFER, this.ringBuffer), e.bindBuffer(e.ELEMENT_ARRAY_BUFFER, this.ringIndexBuffer);
				let n = hs * Float32Array.BYTES_PER_ELEMENT;
				e.enableVertexAttribArray(0), e.vertexAttribPointer(0, 2, e.FLOAT, !1, n, 0), e.enableVertexAttribArray(1), e.vertexAttribPointer(1, 2, e.FLOAT, !1, n, 2 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(2), e.vertexAttribPointer(2, 3, e.FLOAT, !1, n, 4 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(3), e.vertexAttribPointer(3, 1, e.FLOAT, !1, n, 7 * Float32Array.BYTES_PER_ELEMENT), e.enableVertexAttribArray(4), e.vertexAttribPointer(4, 1, e.FLOAT, !1, n, 8 * Float32Array.BYTES_PER_ELEMENT), e.bindVertexArray(null), e.bindBuffer(e.ARRAY_BUFFER, null);
			}
			this._initializeTexturedVertexArray(this.triangleVao, this.triangleBuffer), this._initializeTexturedVertexArray(this.trailVao, this.trailBuffer), e.bindTexture(e.TEXTURE_2D, this.ringTexture), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.CLAMP_TO_EDGE), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.CLAMP_TO_EDGE), e.texImage2D(e.TEXTURE_2D, 0, e.R8, 256, 128, 0, e.RED, e.UNSIGNED_BYTE, li), e.bindTexture(e.TEXTURE_2D, this.triangleTexture), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.CLAMP_TO_EDGE), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.CLAMP_TO_EDGE), e.texImage2D(e.TEXTURE_2D, 0, e.SRGB8_ALPHA8, 128, 128, 0, e.RGBA, e.UNSIGNED_BYTE, z), e.bindTexture(e.TEXTURE_2D, this.triangleOverlayTexture), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.CLAMP_TO_EDGE), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.CLAMP_TO_EDGE), e.texImage2D(e.TEXTURE_2D, 0, e.SRGB8_ALPHA8, 128, 128, 0, e.RGBA, e.UNSIGNED_BYTE, st), e.bindTexture(e.TEXTURE_2D, this.trailTexture), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.REPEAT), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.REPEAT), e.texImage2D(e.TEXTURE_2D, 0, e.SRGB8_ALPHA8, 512, 512, 0, e.RGBA, e.UNSIGNED_BYTE, aa), e.bindTexture(e.TEXTURE_2D, this.circleTexture), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.REPEAT), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.REPEAT), e.texImage2D(e.TEXTURE_2D, 0, e.SRGB8_ALPHA8, 512, 512, 0, e.RGBA, e.UNSIGNED_BYTE, R), e.bindTexture(e.TEXTURE_2D, null), this.contextLost = !1, this.available = !0, this.sceneBackgroundSource && (this.sceneBackgroundUploadRetryPending = !this._replaceSceneBackgroundTexture(this.sceneBackgroundSource)), this.width > 0 && this.height > 0 && this._allocateTargets(this._targetNeeds);
		} catch (e) {
			console.warn("[BAClickFX] WebGL2 Scene 初始化失败:", e), this.available = !1, this._deleteResources();
		}
	}
	_initializeTexturedVertexArray(e, t) {
		let n = this.gl;
		n.bindVertexArray(e), n.bindBuffer(n.ARRAY_BUFFER, t);
		let r = gs * Float32Array.BYTES_PER_ELEMENT;
		n.enableVertexAttribArray(0), n.vertexAttribPointer(0, 2, n.FLOAT, !1, r, 0), n.enableVertexAttribArray(1), n.vertexAttribPointer(1, 2, n.FLOAT, !1, r, 2 * Float32Array.BYTES_PER_ELEMENT), n.enableVertexAttribArray(2), n.vertexAttribPointer(2, 3, n.FLOAT, !1, r, 4 * Float32Array.BYTES_PER_ELEMENT), n.enableVertexAttribArray(3), n.vertexAttribPointer(3, 1, n.FLOAT, !1, r, 7 * Float32Array.BYTES_PER_ELEMENT), n.enableVertexAttribArray(4), n.vertexAttribPointer(4, 1, n.FLOAT, !1, r, 8 * Float32Array.BYTES_PER_ELEMENT), n.bindVertexArray(null), n.bindBuffer(n.ARRAY_BUFFER, null);
	}
	_handleContextLost(e) {
		e?.preventDefault?.(), this.ringIndexBuffer = null, this._ringUploadedIndexVersion = -1, this.uniformLocations?.clear(), this.contextLost = !0, this.available = !1, this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.sceneBackgroundUploadRetryPending = this.sceneBackgroundSource !== null;
	}
	_handleContextRestored() {
		this._forgetResourceReferences(), this._initialize(), this.failedResizeSignature = null;
	}
	_forgetResourceReferences() {
		this.uniformLocations?.clear(), this.sourceTarget = null, this.bloomSourceTarget = null, this.sceneOverlayTarget = null, this.levels = [], this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.failedResizeSignature = null, this.programs = null, this.emissionBuffer = null, this.emissionVao = null, this.sceneDiskBuffer = null, this.sceneDiskVao = null, this.ringBuffer = null, this.ringIndexBuffer = null, this._ringUploadedIndexVersion = -1, this.ringVao = null, this.ringTexture = null, this.triangleBuffer = null, this.triangleVao = null, this.trailBuffer = null, this.trailVao = null, this.triangleTexture = null, this.triangleOverlayTexture = null, this.trailTexture = null, this.circleTexture = null, this.transparentBloomTexture = null, this.sceneBackgroundTexture = null, this.sceneBackgroundTarget = null, this.fullscreenVao = null, this.vertexCount = 0, this.sceneDiskVertexCount = 0, this.ringVertexCount = 0, this.triangleVertexCount = 0, this.ringIndexCount = 0, this._ringTopologyCount = 0, this.trailVertexCount = 0, this.stats.vertexCount = 0, this.stats.sceneVertexCount = 0, this.stats.sceneDiskVertexCount = 0, this.stats.sceneRingVertexCount = 0, this.stats.sceneTriangleVertexCount = 0, this.stats.sceneTrailVertexCount = 0, this.stats.diskVertexCount = 0, this.stats.ringVertexCount = 0, this.stats.triangleVertexCount = 0, this.stats.trailVertexCount = 0, this.stats.levelCount = 0, this.stats.bloomPixels = 0;
	}
	_createTarget(e, t) {
		let n = this.gl, r = n.createTexture(), i = n.createFramebuffer();
		if (!r || !i) throw n.deleteTexture(r), n.deleteFramebuffer(i), Error("WebGL2 无法创建 Bloom RenderTarget");
		try {
			if (n.bindTexture(n.TEXTURE_2D, r), n.texParameteri(n.TEXTURE_2D, n.TEXTURE_MIN_FILTER, n.LINEAR), n.texParameteri(n.TEXTURE_2D, n.TEXTURE_MAG_FILTER, n.LINEAR), n.texParameteri(n.TEXTURE_2D, n.TEXTURE_WRAP_S, n.CLAMP_TO_EDGE), n.texParameteri(n.TEXTURE_2D, n.TEXTURE_WRAP_T, n.CLAMP_TO_EDGE), n.texImage2D(n.TEXTURE_2D, 0, n.RGBA16F, e, t, 0, n.RGBA, n.HALF_FLOAT, null), n.bindFramebuffer(n.FRAMEBUFFER, i), n.framebufferTexture2D(n.FRAMEBUFFER, n.COLOR_ATTACHMENT0, n.TEXTURE_2D, r, 0), n.checkFramebufferStatus(n.FRAMEBUFFER) !== n.FRAMEBUFFER_COMPLETE) throw Error("WebGL2 浮点 Bloom Framebuffer 不完整");
			return n.bindFramebuffer(n.FRAMEBUFFER, null), n.bindTexture(n.TEXTURE_2D, null), {
				texture: r,
				framebuffer: i,
				width: e,
				height: t
			};
		} catch (e) {
			throw n.bindFramebuffer(n.FRAMEBUFFER, null), n.bindTexture(n.TEXTURE_2D, null), n.deleteFramebuffer(i), n.deleteTexture(r), e;
		}
	}
	_deleteTargets() {
		let e = this.gl;
		if (e && !this.contextLost) {
			$(e, this.sourceTarget), $(e, this.bloomSourceTarget), $(e, this.sceneOverlayTarget), $(e, this.sceneBackgroundTarget);
			for (let t of this.levels) $(e, t.down), $(e, t.scratch), $(e, t.up);
		}
		this.sourceTarget = null, this.bloomSourceTarget = null, this.sceneOverlayTarget = null, this.sceneBackgroundTarget = null, this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.levels = [], this.stats.levelCount = 0, this.stats.bloomPixels = 0;
	}
	releaseFrameResources({ preservePresentation: e = !1 } = {}) {
		this._deleteTargets(), this.beginFrame(), this.idleFrameResourcesReleased = e, !e && (this.displayWidth = 1, this.displayHeight = 1, this.sourceWidth = 0, this.sourceHeight = 0, this.width = 0, this.height = 0, this.dpr = 1, this.resolutionScale = 0, this.diffusion = 0, this.sampleScale = 1, this.failedResizeSignature = null, this.canvas && (this.canvas.width !== 1 || this.canvas.height !== 1) && (this.canvas.width = 1, this.canvas.height = 1));
	}
	_releaseGeometryResources() {
		let e = this.gl;
		if (e && !this.contextLost) {
			let t = e.getParameter(e.VERTEX_ARRAY_BINDING), n = e.getParameter(e.ARRAY_BUFFER_BINDING);
			try {
				for (let t of [
					this.emissionBuffer,
					this.sceneDiskBuffer,
					this.ringBuffer,
					this.triangleBuffer,
					this.trailBuffer
				]) t && (e.bindBuffer(e.ARRAY_BUFFER, t), e.bufferData(e.ARRAY_BUFFER, 0, e.DYNAMIC_DRAW));
				this.ringIndexBuffer && (e.bindVertexArray(this.ringVao), e.bindBuffer(e.ELEMENT_ARRAY_BUFFER, this.ringIndexBuffer), e.bufferData(e.ELEMENT_ARRAY_BUFFER, 0, e.STATIC_DRAW));
			} finally {
				e.bindVertexArray(t), e.bindBuffer(e.ARRAY_BUFFER, n);
			}
		}
		this._releaseGeometry();
	}
	_deleteResources() {
		if (this.uniformLocations?.clear(), !this.gl) return;
		let e = this.gl;
		if (this._deleteTargets(), this.programs) for (let t of Object.values(this.programs)) t && e.deleteProgram(t);
		e.deleteBuffer(this.emissionBuffer), e.deleteVertexArray(this.emissionVao), e.deleteBuffer(this.sceneDiskBuffer), e.deleteVertexArray(this.sceneDiskVao), e.deleteBuffer(this.ringBuffer), e.deleteBuffer(this.ringIndexBuffer), e.deleteVertexArray(this.ringVao), e.deleteTexture(this.ringTexture), e.deleteBuffer(this.triangleBuffer), e.deleteVertexArray(this.triangleVao), e.deleteBuffer(this.trailBuffer), e.deleteVertexArray(this.trailVao), e.deleteTexture(this.triangleTexture), e.deleteTexture(this.triangleOverlayTexture), e.deleteTexture(this.trailTexture), e.deleteTexture(this.circleTexture), e.deleteTexture(this.transparentBloomTexture), e.deleteTexture(this.sceneBackgroundTexture), e.deleteVertexArray(this.fullscreenVao), this.programs = null, this.emissionBuffer = null, this.emissionVao = null, this.sceneDiskBuffer = null, this.sceneDiskVao = null, this.ringBuffer = null, this.ringIndexBuffer = null, this._ringUploadedIndexVersion = -1, this.ringVao = null, this.ringTexture = null, this.triangleBuffer = null, this.triangleVao = null, this.trailBuffer = null, this.trailVao = null, this.triangleTexture = null, this.triangleOverlayTexture = null, this.trailTexture = null, this.circleTexture = null, this.transparentBloomTexture = null, this.sceneBackgroundTexture = null, this.sceneBackgroundTarget = null, this.sceneBackgroundFrameReady = !1, this.fullscreenVao = null, this.stats.vertexCount = 0, this.stats.sceneVertexCount = 0, this.stats.sceneDiskVertexCount = 0, this.stats.sceneRingVertexCount = 0, this.stats.sceneTriangleVertexCount = 0, this.stats.sceneTrailVertexCount = 0, this.stats.diskVertexCount = 0, this.stats.ringVertexCount = 0, this.stats.triangleVertexCount = 0, this.stats.trailVertexCount = 0, this.stats.levelCount = 0, this.stats.bloomPixels = 0;
	}
	_discardPendingErrors() {
		let e = this.gl;
		if (e && typeof e.getError == "function") {
			for (let t = 0; t < 8; t++) if (e.getError() === e.NO_ERROR) return;
		}
	}
	_createSceneBackgroundTexture(e) {
		let t = this.gl, n = t?.createTexture();
		if (!t || !n) return null;
		let r = t.getParameter(t.TEXTURE_BINDING_2D), i = t.getParameter(t.UNPACK_FLIP_Y_WEBGL), a = t.getParameter(t.UNPACK_PREMULTIPLY_ALPHA_WEBGL);
		try {
			this._discardPendingErrors(), t.bindTexture(t.TEXTURE_2D, n), t.texParameteri(t.TEXTURE_2D, t.TEXTURE_MIN_FILTER, t.LINEAR), t.texParameteri(t.TEXTURE_2D, t.TEXTURE_MAG_FILTER, t.LINEAR), t.texParameteri(t.TEXTURE_2D, t.TEXTURE_WRAP_S, t.CLAMP_TO_EDGE), t.texParameteri(t.TEXTURE_2D, t.TEXTURE_WRAP_T, t.CLAMP_TO_EDGE), t.pixelStorei(t.UNPACK_FLIP_Y_WEBGL, !1), t.pixelStorei(t.UNPACK_PREMULTIPLY_ALPHA_WEBGL, !1), t.texImage2D(t.TEXTURE_2D, 0, t.SRGB8_ALPHA8, t.RGBA, t.UNSIGNED_BYTE, e);
			let r = t.getError();
			if (r !== t.NO_ERROR) throw Error(`WebGL2 背景纹理上传错误码 ${r}`);
			return n;
		} catch (e) {
			return console.warn("[BAClickFX] Scene 背景无法上传，保留透明回退:", e), t.deleteTexture(n), null;
		} finally {
			t.pixelStorei(t.UNPACK_FLIP_Y_WEBGL, i), t.pixelStorei(t.UNPACK_PREMULTIPLY_ALPHA_WEBGL, a), t.bindTexture(t.TEXTURE_2D, r);
		}
	}
	_replaceSceneBackgroundTexture(e) {
		let t = Fs(e);
		if (!t || !this.gl || this.contextLost) return !1;
		let n = this._createSceneBackgroundTexture(e);
		if (!n) return !1;
		let r = !!this.sourceTarget && this.sourceWidth > 0 && this.sourceHeight > 0, i = r ? this._createSceneBackgroundTarget(n, t.width, t.height) : null;
		if (r && !i) return this.gl.deleteTexture(n), !1;
		let a = this.sceneBackgroundTexture, o = this.sceneBackgroundTarget;
		return this.sceneBackgroundTexture = n, this.sceneBackgroundTarget = i, this.sceneBackgroundSource = e, this.sceneBackgroundWidth = t.width, this.sceneBackgroundHeight = t.height, this.sceneBackgroundFrameReady = !1, this.sceneBackgroundUploadRetryPending = !1, this.failedResizeSignature = null, this.gl.deleteTexture(a), $(this.gl, o), !0;
	}
	setCompositingReference(e, t = {}) {
		if (e === null) return this.gl?.deleteTexture(this.sceneBackgroundTexture), $(this.gl, this.sceneBackgroundTarget), this.sceneBackgroundSource = null, this.sceneBackgroundWidth = 0, this.sceneBackgroundHeight = 0, this.sceneBackgroundTexture = null, this.sceneBackgroundTarget = null, this.sceneBackgroundFrameReady = !1, this.sceneBackgroundUploadRetryPending = !1, this.failedResizeSignature = null, !0;
		if (t.fit !== void 0 && t.fit !== "cover") return !1;
		if (this.contextLost || !this.gl) {
			let t = Fs(e);
			return t ? (this.sceneBackgroundSource = e, this.sceneBackgroundWidth = t.width, this.sceneBackgroundHeight = t.height, this.sceneBackgroundFrameReady = !1, this.sceneBackgroundUploadRetryPending = !0, !0) : !1;
		}
		return this._replaceSceneBackgroundTexture(e);
	}
	_getSceneBackgroundUvScale(e = this.sceneBackgroundWidth, t = this.sceneBackgroundHeight) {
		let n = e / t, r = this.displayWidth / this.displayHeight;
		return n > r ? [r / n, 1] : [1, n / r];
	}
	_createSceneBackgroundTarget(e, t, n) {
		if (!e || !this.programs?.sceneBackground || !this.sourceTarget || this.sourceWidth <= 0 || this.sourceHeight <= 0) return null;
		let r = this.gl, i = this.programs.sceneBackground, a = this._getSceneBackgroundUvScale(t, n), o = null;
		try {
			o = this._createTarget(this.sourceWidth, this.sourceHeight), r.disable(r.BLEND), r.useProgram(i), this._bindTexture(i, "u_background", e, 0), r.uniform2f(this._getUniformLocation(i, "u_uvScale"), a[0], a[1]), this._drawFullscreen(i, o, this.sourceWidth, this.sourceHeight);
			let t = r.getError();
			if (t !== r.NO_ERROR) throw Error(`WebGL2 Scene 背景解析错误码 ${t}`);
			return o;
		} catch (e) {
			return console.warn("[BAClickFX] Scene 背景缓冲创建失败，保留现有背景:", e), $(r, o), this._discardPendingErrors(), null;
		}
	}
	_rebuildSceneBackgroundTarget() {
		let e = this._createSceneBackgroundTarget(this.sceneBackgroundTexture, this.sceneBackgroundWidth, this.sceneBackgroundHeight);
		return e ? ($(this.gl, this.sceneBackgroundTarget), this.sceneBackgroundTarget = e, !0) : ($(this.gl, this.sceneBackgroundTarget), this.sceneBackgroundTarget = null, !1);
	}
	_copySceneBackgroundToTarget(e) {
		if (!this.sceneBackgroundTarget || !e) return !1;
		let t = this.gl;
		return t.bindFramebuffer(t.READ_FRAMEBUFFER, this.sceneBackgroundTarget.framebuffer), t.bindFramebuffer(t.DRAW_FRAMEBUFFER, e.framebuffer), t.blitFramebuffer(0, 0, this.sourceWidth, this.sourceHeight, 0, 0, this.sourceWidth, this.sourceHeight, t.COLOR_BUFFER_BIT, t.NEAREST), t.bindFramebuffer(t.FRAMEBUFFER, e.framebuffer), !0;
	}
	_ensureBloomSourceTarget() {
		return this.bloomSourceTarget?.width === this.sourceWidth && this.bloomSourceTarget?.height === this.sourceHeight || ($(this.gl, this.bloomSourceTarget), this.bloomSourceTarget = this._createTarget(this.sourceWidth, this.sourceHeight), this.bloomSourceTarget !== null);
	}
	_allocateTargets(e = {}, t = !1) {
		if (this.idleFrameResourcesReleased = !1, !this.available || !this.gl || this.width <= 0 || this.height <= 0) return !1;
		try {
			t || (this._deleteTargets(), this.sourceTarget = this._createTarget(this.sourceWidth, this.sourceHeight)), e.coverage !== !1 && !this.sceneOverlayTarget && (this.sceneOverlayTarget = this._createTarget(this.sourceWidth, this.sourceHeight));
			let n = fs(this.sourceWidth, this.sourceHeight, this.resolutionScale, this.diffusion), r = n.levelCount;
			this.sampleScale = n.sampleScale;
			let i = this.width, a = this.height, o = e.bloom !== !1 && this.levels.length === 0;
			for (let e = 0; o && e < r; e++) {
				let t = {
					width: i,
					height: a,
					down: null,
					scratch: null,
					up: null
				};
				if (this.levels.push(t), t.down = this._createTarget(i, a), t.up = e === r - 1 ? null : this._createTarget(i, a), i === 1 && a === 1) break;
				i = Math.max(1, i >> 1), a = Math.max(1, a >> 1);
			}
			if (this.sceneBackgroundTexture && !this.sceneBackgroundTarget && !this._rebuildSceneBackgroundTarget()) throw Error("WebGL2 Scene 背景目标重建失败");
			return this.stats.levelCount = this.levels.length, this.stats.bloomPixels = this.levels.reduce((e, t) => e + t.width * t.height, 0), this.failedResizeSignature = null, !0;
		} catch (t) {
			return console.warn("[BAClickFX] WebGL2 Scene 缓冲创建失败:", t), this.failedResizeSignature = this._createResizeSignature(this.sourceWidth, this.sourceHeight, this.width, this.height, this.diffusion, e), this._deleteTargets(), this._discardPendingErrors(), !1;
		}
	}
	_createResizeSignature(e, t, n, r, i, a = {}) {
		return `${e}:${t}:${n}:${r}:${i}:${a.coverage !== !1}:${a.bloom !== !1}`;
	}
	resize(e, t, n, r, i, a = {}) {
		this._targetNeeds = a;
		let o = Math.max(1, e), s = Math.max(1, t), c = Ps(n, 1, 4), l = Ps(r, .1, .75), u = Math.max(1, Math.round(o * c)), d = Math.max(1, Math.round(s * c)), f = Math.max(1, Math.floor(u * l)), p = Math.max(1, Math.floor(d * l)), m = Ps(i, 0, 10), h = this._createResizeSignature(u, d, f, p, m, a);
		if (h === this.failedResizeSignature) return !1;
		if (u > this.maximumTextureSize || d > this.maximumTextureSize || u > this.maximumViewportWidth || d > this.maximumViewportHeight) return this.failedResizeSignature = h, console.warn("[BAClickFX] WebGL2 Scene 尺寸超过设备上限"), this._deleteTargets(), !1;
		if (this.sceneBackgroundUploadRetryPending && (this.sceneBackgroundUploadRetryPending = !1, !this._replaceSceneBackgroundTexture(this.sceneBackgroundSource))) return !1;
		let g = fs(u, d, l, m), _ = this._hasTargetLayout(u, d, f, p, g.levelCount, {
			coverage: !1,
			bloom: !1
		});
		return this.displayWidth = o, this.displayHeight = s, this.dpr = c, this.resolutionScale = l, this.diffusion = m, this.sourceWidth = u, this.sourceHeight = d, this.width = f, this.height = p, this.sampleScale = g.sampleScale, _ ? (this.failedResizeSignature = null, this._hasRequiredTargets(a) ? this.available : this._allocateTargets(a, !0)) : (this.canvas.width = u, this.canvas.height = d, this._allocateTargets(a));
	}
	_getUniformLocation(e, t) {
		this.uniformLocations ?? (this.uniformLocations = /* @__PURE__ */ new Map());
		let n = this.uniformLocations.get(e);
		return n || (n = /* @__PURE__ */ new Map(), this.uniformLocations.set(e, n)), n.has(t) || n.set(t, this.gl.getUniformLocation(e, t)), n.get(t);
	}
	_drawTexturedAdditiveBatch(e, t, n, r, i = !0, a = !1, o = !1) {
		if (e <= 0) return;
		let s = this.gl, c = this.programs.triangle;
		r ? s.blendFuncSeparate(s.ONE, s.ONE, s.ONE, s.ONE_MINUS_SRC_ALPHA) : s.blendFuncSeparate(s.ONE, s.ONE, s.ZERO, s.ONE), s.useProgram(c), s.uniform1i(this._getUniformLocation(c, "u_transparentOverlay"), +!!r), s.uniform1i(this._getUniformLocation(c, "u_alphaModulatesEmission"), +!!i), s.uniform1i(this._getUniformLocation(c, "u_antialiasGeometryCoverage"), +!!a), s.uniform1i(this._getUniformLocation(c, "u_roundTriangle"), +!!o), s.uniform2f(this._getUniformLocation(c, "u_displaySize"), this.displayWidth, this.displayHeight), s.activeTexture(s.TEXTURE0), s.bindTexture(s.TEXTURE_2D, n), s.uniform1i(this._getUniformLocation(c, "u_texture"), 0), s.bindVertexArray(t), s.drawArrays(s.TRIANGLES, 0, e);
	}
	_drawGeometryBatches(e, t = !1, n = null) {
		let r = this.gl, i = Math.max(0, n?.disk ?? 1), a = Math.max(0, n?.ring ?? 1);
		if (r.enable(r.BLEND), r.blendEquation(r.FUNC_ADD), this.sceneDiskVertexCount > 0) {
			let e = this.programs.sceneDisk;
			r.blendFunc(r.ONE, r.ONE_MINUS_SRC_ALPHA), r.useProgram(e), r.uniform2f(this._getUniformLocation(e, "u_displaySize"), this.displayWidth, this.displayHeight), r.uniform1f(this._getUniformLocation(e, "u_emissionScale"), i), r.activeTexture(r.TEXTURE0), r.bindTexture(r.TEXTURE_2D, this.circleTexture), r.uniform1i(this._getUniformLocation(e, "u_texture"), 0), r.bindVertexArray(this.sceneDiskVao), r.drawArrays(r.TRIANGLES, 0, this.sceneDiskVertexCount);
		}
		if (this._drawTexturedAdditiveBatch(this.trailVertexCount, this.trailVao, this.trailTexture, t, !1, !0), this.vertexCount > 0) {
			t ? r.blendFuncSeparate(r.ONE, r.ONE, r.ONE, r.ONE_MINUS_SRC_ALPHA) : r.blendFuncSeparate(r.ONE, r.ONE, r.ZERO, r.ONE), r.useProgram(e);
			let n = this._getUniformLocation(e, "u_transparentOverlay");
			n !== null && r.uniform1i(n, +!!t), r.uniform2f(this._getUniformLocation(e, "u_displaySize"), this.displayWidth, this.displayHeight), r.bindVertexArray(this.emissionVao), r.drawArrays(r.TRIANGLES, 0, this.vertexCount);
		}
		if (this.ringVertexCount > 0) {
			let e = this.programs.dissolveRing;
			t ? r.blendFuncSeparate(r.ONE, r.ONE, r.ONE, r.ONE_MINUS_SRC_ALPHA) : r.blendFuncSeparate(r.SRC_ALPHA, r.ONE, r.ZERO, r.ONE), r.useProgram(e), r.uniform1i(this._getUniformLocation(e, "u_transparentOverlay"), +!!t), r.uniform1f(this._getUniformLocation(e, "u_emissionScale"), a), r.uniform2f(this._getUniformLocation(e, "u_displaySize"), this.displayWidth, this.displayHeight), r.activeTexture(r.TEXTURE0), r.bindTexture(r.TEXTURE_2D, this.ringTexture), r.uniform1i(this._getUniformLocation(e, "u_texture"), 0), r.bindVertexArray(this.ringVao), r.drawElements(r.TRIANGLES, this.ringIndexCount, r.UNSIGNED_INT, 0);
		}
		this.triangleVertexCount > 0 && this._drawTexturedAdditiveBatch(this.triangleVertexCount, this.triangleVao, t ? this.triangleOverlayTexture : this.triangleTexture, t, !0, !1, !0), r.disable(r.BLEND);
	}
	_uploadGeometryBuffer(e, t, n, r) {
		if (n <= 0) return;
		let i = this.gl;
		i.bindBuffer(i.ARRAY_BUFFER, e), i.bufferData(i.ARRAY_BUFFER, t.subarray(0, n * r), i.DYNAMIC_DRAW);
	}
	_uploadGeometryBatches() {
		this._prepareRingIndices(), this._uploadGeometryBuffer(this.sceneDiskBuffer, this.sceneDiskVertexData, this.sceneDiskVertexCount, ms), this._uploadGeometryBuffer(this.trailBuffer, this.trailVertexData, this.trailVertexCount, _s), this._uploadGeometryBuffer(this.emissionBuffer, this.vertexData, this.vertexCount, ps), this._uploadGeometryBuffer(this.ringBuffer, this.ringVertexData, this.ringVertexCount, hs), this.ringIndexCount > 0 && this._ringUploadedIndexVersion !== this._ringIndexVersion && (this.gl.bindVertexArray(this.ringVao), this.gl.bindBuffer(this.gl.ELEMENT_ARRAY_BUFFER, this.ringIndexBuffer), this.gl.bufferData(this.gl.ELEMENT_ARRAY_BUFFER, this.ringIndexData.subarray(0, this.ringIndexCount), this.gl.STATIC_DRAW), this.gl.bindVertexArray(null), this._ringUploadedIndexVersion = this._ringIndexVersion), this._uploadGeometryBuffer(this.triangleBuffer, this.triangleVertexData, this.triangleVertexCount, gs);
	}
	_renderScaledBloomSource(e) {
		let t = Math.max(0, e.diskEmissionScale ?? 1), n = Math.max(0, e.ringEmissionScale ?? 1);
		if (this.bloomSourceFrameReady = !1, t === 1 && n === 1) return $(this.gl, this.bloomSourceTarget), this.bloomSourceTarget = null, !0;
		if (!this._ensureBloomSourceTarget()) return !1;
		let r = this.gl;
		return r.bindFramebuffer(r.FRAMEBUFFER, this.bloomSourceTarget.framebuffer), r.viewport(0, 0, this.sourceWidth, this.sourceHeight), r.clearColor(0, 0, 0, 0), r.clear(r.COLOR_BUFFER_BIT), this._copySceneBackgroundToTarget(this.bloomSourceTarget), this._drawGeometryBatches(this.programs.scene, e.outputCompositing === "browser-overlay", {
			disk: t,
			ring: n
		}), this.bloomSourceFrameReady = !0, !0;
	}
	renderScene(e = {}) {
		if (!this.sceneEnabled || !this.available || this.contextLost || !this.programs?.scene || !this.sourceTarget) return !1;
		let t = this.gl, n = e.outputCompositing === "browser-overlay" && !K(e.hostCompositing);
		try {
			if (n && !this.sceneOverlayTarget && !this._allocateTargets({
				coverage: !0,
				bloom: !1
			}, !0)) return !1;
			if (t.bindFramebuffer(t.FRAMEBUFFER, this.sourceTarget.framebuffer), t.viewport(0, 0, this.sourceWidth, this.sourceHeight), t.clearColor(0, 0, 0, 0), t.clear(t.COLOR_BUFFER_BIT), this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = this._copySceneBackgroundToTarget(this.sourceTarget), this.stats.sceneVertexCount = this.vertexCount + this.triangleVertexCount + this.trailVertexCount, this.stats.sceneDiskVertexCount = this.sceneDiskVertexCount, this.stats.sceneRingVertexCount = this.ringIndexCount, this.stats.sceneTriangleVertexCount = this.triangleVertexCount, this.stats.sceneTrailVertexCount = this.trailVertexCount, this._prepareRingIndices(), !this._hasGeometry()) return n && (this.sceneOverlayFrameReady = this._renderSceneOverlay()), this.sceneFrameReady = !0, !0;
			if (this._uploadGeometryBatches(), this._drawGeometryBatches(this.programs.scene, e.outputCompositing === "browser-overlay"), e.bloomEnabled !== !1 && !this._renderScaledBloomSource(e)) throw Error("WebGL2 独立点击 Bloom 源生成失败");
			if (n && (this.sceneOverlayFrameReady = this._renderSceneOverlay(), !this.sceneOverlayFrameReady)) throw Error("WebGL2 Scene 传输上界生成失败");
			let r = t.getError();
			if (r !== t.NO_ERROR) throw Error(`WebGL2 错误码 ${r}`);
			return this.sceneFrameReady = !0, !0;
		} catch (e) {
			return console.warn("[BAClickFX] WebGL2 清晰特效渲染失败:", e), this._ringUploadedIndexVersion = -1, this.clear(), this._deleteTargets(), this.available = !1, !1;
		}
	}
	_bindTexture(e, t, n, r) {
		let i = this.gl;
		i.activeTexture(i.TEXTURE0 + r), i.bindTexture(i.TEXTURE_2D, n), i.uniform1i(this._getUniformLocation(e, t), r);
	}
	_drawFullscreen(e, t, n, r) {
		let i = this.gl;
		i.bindFramebuffer(i.FRAMEBUFFER, t?.framebuffer ?? null), i.viewport(0, 0, n, r), i.useProgram(e), i.bindVertexArray(this.fullscreenVao), i.drawArrays(i.TRIANGLES, 0, 3);
	}
	_renderEmission(e) {
		let t = this.gl, n = e.outputCompositing === "browser-overlay";
		t.bindFramebuffer(t.FRAMEBUFFER, this.sourceTarget.framebuffer), t.viewport(0, 0, this.sourceWidth, this.sourceHeight), t.clearColor(0, 0, 0, 0), t.clear(t.COLOR_BUFFER_BIT), this._uploadGeometryBatches(), this._drawGeometryBatches(this.programs.emission, n);
	}
	_renderPrefilter(e) {
		let t = this.gl, n = this.programs.prefilter, r = this.levels[0], i = this.bloomSourceFrameReady ? this.bloomSourceTarget : this.sourceTarget, a = Number.isFinite(e.softKnee) ? Ps(e.softKnee, 0, 1) : 0, o = k(e.clamp);
		t.useProgram(n), this._bindTexture(n, "u_source", i.texture, 0), t.uniform2f(this._getUniformLocation(n, "u_sourceTexel"), 1 / this.sourceWidth, 1 / this.sourceHeight), t.uniform1f(this._getUniformLocation(n, "u_threshold"), O(e.threshold)), t.uniform1f(this._getUniformLocation(n, "u_softKnee"), a), t.uniform1f(this._getUniformLocation(n, "u_clampMax"), o), this._drawFullscreen(n, r.down, r.width, r.height);
	}
	_renderSceneOverlay() {
		if (!this.sourceTarget || !this.sceneOverlayTarget || !this.programs?.sceneOverlay) return !1;
		let e = this.programs.sceneOverlay;
		return this.gl.useProgram(e), this._bindTexture(e, "u_scene", this.sourceTarget.texture, 0), this._drawFullscreen(e, this.sceneOverlayTarget, this.sourceWidth, this.sourceHeight), !0;
	}
	_renderDownsample(e, t) {
		let n = this.gl, r = this.programs.downsample;
		n.useProgram(r), this._bindTexture(r, "u_source", e.down.texture, 0), n.uniform2f(this._getUniformLocation(r, "u_sourceTexel"), 1 / e.width, 1 / e.height), this._drawFullscreen(r, t.down, t.width, t.height);
	}
	_renderUpsample(e, t, n) {
		let r = this.gl, i = this.programs.upsample;
		return r.useProgram(i), this._bindTexture(i, "u_accumulatedCoarse", n, 0), this._bindTexture(i, "u_currentFine", e.down.texture, 1), r.uniform2f(this._getUniformLocation(i, "u_accumulatedCoarseTexel"), 1 / t.width, 1 / t.height), r.uniform1f(this._getUniformLocation(i, "u_sampleScale"), this.sampleScale), this._drawFullscreen(i, e.up, e.width, e.height), e.up.texture;
	}
	_renderFinal(e, t, n = !1, r = !1, i = !1, a = D(t.intensity)) {
		let o = this.gl, s = this.programs.final;
		o.bindFramebuffer(o.FRAMEBUFFER, null), o.viewport(0, 0, this.canvas.width, this.canvas.height), o.disable(o.BLEND), o.clearColor(0, 0, 0, 0), o.clear(o.COLOR_BUFFER_BIT), o.useProgram(s), this._bindTexture(s, "u_bloom", e, 0), this._bindTexture(s, "u_scene", n ? i ? this.sceneOverlayTarget.texture : this.sourceTarget.texture : e, 1), this._bindTexture(s, "u_background", r ? this.sceneBackgroundTarget.texture : e, 2), this._bindTexture(s, "u_sceneEnergy", n ? this.sourceTarget.texture : e, 3), o.uniform1i(this._getUniformLocation(s, "u_hasScene"), +!!n), o.uniform1i(this._getUniformLocation(s, "u_hasBackground"), +!!r), o.uniform1i(this._getUniformLocation(s, "u_transparentOverlay"), +(t.outputCompositing === "browser-overlay")), o.uniform1i(this._getUniformLocation(s, "u_visualMaxAlpha"), +(t.overlayAlphaPolicy === "visual-max")), o.uniform1i(this._getUniformLocation(s, "u_brightUnknownBackground"), +(t.overlayColorCompensation === "bright-core")), o.uniform1i(this._getUniformLocation(s, "u_hostAdditive"), +!!K(t.hostCompositing)), o.uniform2f(this._getUniformLocation(s, "u_bloomTexel"), 1 / this.width, 1 / this.height), o.uniform1f(this._getUniformLocation(s, "u_sampleScale"), this.sampleScale), o.uniform1f(this._getUniformLocation(s, "u_intensity"), a), o.uniform1f(this._getUniformLocation(s, "u_overlayAlphaLimit"), Ps(t.overlayAlphaLimit ?? 1, 0, 1)), o.uniform1f(this._getUniformLocation(s, "u_opacity"), Ps(t.opacity ?? 1, 0, 1)), o.bindVertexArray(this.fullscreenVao), o.drawArrays(o.TRIANGLES, 0, 3);
	}
	_getTransparentBloomTexture() {
		if (this.transparentBloomTexture) return this.transparentBloomTexture;
		let e = this.gl, t = e.createTexture();
		if (!t) throw Error("WebGL2 无法创建透明 Bloom 纹理");
		try {
			return e.bindTexture(e.TEXTURE_2D, t), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MIN_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_MAG_FILTER, e.LINEAR), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_S, e.CLAMP_TO_EDGE), e.texParameteri(e.TEXTURE_2D, e.TEXTURE_WRAP_T, e.CLAMP_TO_EDGE), e.texImage2D(e.TEXTURE_2D, 0, e.RGBA8, 1, 1, 0, e.RGBA, e.UNSIGNED_BYTE, /* @__PURE__ */ new Uint8Array(4)), this.transparentBloomTexture = t, t;
		} catch (n) {
			throw e.deleteTexture(t), n;
		} finally {
			e.bindTexture(e.TEXTURE_2D, null);
		}
	}
	render(e, t = {}) {
		if (!this.available || this.contextLost || !this.sourceTarget) return !1;
		let n = this.gl, r = t.preserveCanvas === !0, i = r && this.sceneEnabled && this.sceneFrameReady, a = i && this.sceneBackgroundFrameReady, o = i && !a && e.outputCompositing === "browser-overlay" && !K(e.hostCompositing) && this.sceneOverlayFrameReady;
		try {
			if (!this._hasGeometry() && !i) return r || this.clear(), !0;
			i || this._renderEmission(e);
			let t = D(e.intensity);
			if (t > 0 && this.levels.length === 0 && !this._allocateTargets({
				coverage: !1,
				bloom: !0
			}, !0)) return !1;
			let s = this.sourceTarget.texture;
			if (t === 0) s = this._getTransparentBloomTexture();
			else {
				this._renderPrefilter(e);
				for (let e = 1; e < this.levels.length; e++) this._renderDownsample(this.levels[e - 1], this.levels[e]);
				s = this.levels.at(-1).down.texture;
				for (let e = this.levels.length - 2; e >= 0; e--) s = this._renderUpsample(this.levels[e], this.levels[e + 1], s);
			}
			this._renderFinal(s, e, i, a, o, t), this.stats.vertexCount = this.vertexCount + this.triangleVertexCount + this.trailVertexCount, this.stats.diskVertexCount = this.sceneDiskVertexCount, this.stats.ringVertexCount = this.ringIndexCount, this.stats.triangleVertexCount = this.triangleVertexCount, this.stats.trailVertexCount = this.trailVertexCount;
			let c = n.getError();
			if (c !== n.NO_ERROR) throw Error(`WebGL2 错误码 ${c}`);
			return !0;
		} catch (e) {
			return console.warn("[BAClickFX] WebGL2 Scene 渲染失败:", e), this._ringUploadedIndexVersion = -1, this.clear(), this._deleteTargets(), this.available = !1, !1;
		}
	}
	clear() {
		this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.stats.vertexCount = 0, this.stats.diskVertexCount = 0, this.stats.ringVertexCount = 0, this.stats.triangleVertexCount = 0, this.stats.trailVertexCount = 0, this.stats.sceneVertexCount = 0, this.stats.sceneDiskVertexCount = 0, this.stats.sceneRingVertexCount = 0, this.stats.sceneTriangleVertexCount = 0, this.stats.sceneTrailVertexCount = 0, this.gl && !this.contextLost && (this.gl.bindFramebuffer(this.gl.FRAMEBUFFER, null), this.gl.viewport(0, 0, this.canvas.width, this.canvas.height), this.gl.clearColor(0, 0, 0, 0), this.gl.clear(this.gl.COLOR_BUFFER_BIT));
	}
	destroy() {
		this.canvas?.removeEventListener?.("webglcontextlost", this._onContextLost), this.canvas?.removeEventListener?.("webglcontextrestored", this._onContextRestored), this._deleteResources(), this._releaseGeometry(), this.available = !1, this.contextLost = !1, this.maximumTextureSize = 0, this.maximumViewportWidth = 0, this.maximumViewportHeight = 0, this.failedResizeSignature = null, this.sceneBackgroundSource = null, this.sceneBackgroundWidth = 0, this.sceneBackgroundHeight = 0, this.sceneBackgroundUploadRetryPending = !1;
	}
}, zs = "bgra8unorm", Bs = Object.freeze([
	"gpuApi",
	"context",
	"adapter",
	"device",
	"extendedConfigure",
	"standardConfigure",
	"deviceLost",
	"unconfigure"
]), Vs = /* @__PURE__ */ new Set([
	"extended-configure-failed",
	"standard-configure-failed",
	"unconfigure-failed"
]);
function Hs() {
	return {
		status: "idle",
		failureStage: null,
		error: null
	};
}
function Us(e) {
	return Object.freeze({
		status: e.status,
		failureStage: e.failureStage,
		error: e.error
	});
}
function Ws() {
	return globalThis.navigator?.gpu ?? null;
}
function Gs(e) {
	try {
		return e?.getPreferredCanvasFormat?.() ?? zs;
	} catch {
		return zs;
	}
}
var Ks = class {
	constructor(e, t = {}) {
		this.canvas = e, this.gpu = t.gpu ?? Ws(), this.powerPreference = t.powerPreference ?? "high-performance", this.onStateChange = typeof t.onStateChange == "function" ? t.onStateChange : null, this.context = null, this.adapter = null, this.device = null, this.status = "pending", this.outputMode = "unconfigured", this.canvasFormat = null, this.preferHdr = null, this.failure = null, this._diagnosticFailureStage = null, this._diagnosticStages = Object.fromEntries(Bs.map((e) => [e, Hs()])), this.ready = this._initialize();
	}
	get available() {
		return this.status === "ready";
	}
	get hdrOutput() {
		return this.outputMode === "extended";
	}
	get diagnostics() {
		let e = Object.fromEntries(Bs.map((e) => [e, Us(this._diagnosticStages[e])]));
		return Object.freeze({
			failureStage: this._diagnosticFailureStage,
			stages: Object.freeze(e)
		});
	}
	_setDiagnosticStage(e, t, n = null, r = null) {
		let i = this._diagnosticStages[e];
		i && (i.status = t, i.failureStage = n, i.error = r);
	}
	_failDiagnosticStage(e, t, n) {
		this._setDiagnosticStage(e, "failed", t, n), this._diagnosticFailureStage = t;
	}
	_resetConfigurationDiagnostics() {
		this._setDiagnosticStage("extendedConfigure", "idle"), this._setDiagnosticStage("standardConfigure", "idle"), this._setDiagnosticStage("unconfigure", "idle"), Vs.has(this._diagnosticFailureStage) && (this._diagnosticFailureStage = null);
	}
	_setStatus(e, t = null) {
		(this.status !== e || this.failure !== t) && (this.status = e, this.failure = t, this.onStateChange?.(e, this));
	}
	async _initialize() {
		try {
			if (this._setDiagnosticStage("gpuApi", "pending"), !this.gpu || typeof this.gpu.requestAdapter != "function") {
				let e = /* @__PURE__ */ Error("当前环境未提供 WebGPU");
				throw this._failDiagnosticStage("gpuApi", "webgpu-api-missing", e), e;
			}
			this._setDiagnosticStage("gpuApi", "succeeded"), this._setDiagnosticStage("context", "pending");
			try {
				this.context = this.canvas?.getContext?.("webgpu") ?? null;
			} catch (e) {
				throw this._failDiagnosticStage("context", "context-unavailable", e), e;
			}
			if (!this.context) {
				let e = /* @__PURE__ */ Error("Canvas 无法创建 WebGPU 上下文");
				throw this._failDiagnosticStage("context", "context-unavailable", e), e;
			}
			this._setDiagnosticStage("context", "succeeded"), this._setDiagnosticStage("adapter", "pending");
			try {
				this.adapter = await this.gpu.requestAdapter({ powerPreference: this.powerPreference });
			} catch (e) {
				throw this._failDiagnosticStage("adapter", "adapter-request-failed", e), e;
			}
			if (!this.adapter) {
				let e = /* @__PURE__ */ Error("浏览器未返回 WebGPU Adapter");
				throw this._failDiagnosticStage("adapter", "adapter-unavailable", e), e;
			}
			this._setDiagnosticStage("adapter", "succeeded"), this._setDiagnosticStage("device", "pending");
			try {
				this.device = await this.adapter.requestDevice();
			} catch (e) {
				throw this._failDiagnosticStage("device", "device-request-failed", e), e;
			}
			if (!this.device) {
				let e = /* @__PURE__ */ Error("浏览器未返回 WebGPU Device");
				throw this._failDiagnosticStage("device", "device-request-failed", e), e;
			}
			return this._setDiagnosticStage("device", "succeeded"), this._watchDeviceLoss(this.device), this._setStatus("ready"), !0;
		} catch (e) {
			return this.status !== "destroyed" && this._setStatus("unavailable", e), !1;
		}
	}
	_watchDeviceLoss(e) {
		e?.lost && typeof e.lost.then == "function" && e.lost.then((t) => {
			if (this.status === "destroyed" || e !== this.device) return;
			this.outputMode = "unconfigured", this.canvasFormat = null, this.preferHdr = null, this._resetConfigurationDiagnostics();
			let n = t ?? /* @__PURE__ */ Error("WebGPU Device 已丢失");
			this._setDiagnosticStage("device", "lost", "device-lost", n), this._setDiagnosticStage("deviceLost", "lost", "device-lost", n), this._diagnosticFailureStage = "device-lost", this._setStatus("lost", n);
		});
	}
	_configureExtended() {
		this.context.configure({
			device: this.device,
			format: "rgba16float",
			alphaMode: "premultiplied",
			toneMapping: { mode: "extended" }
		}), this.canvasFormat = "rgba16float", this.outputMode = "extended";
	}
	_configureStandard() {
		let e = Gs(this.gpu);
		this.context.configure({
			device: this.device,
			format: e,
			alphaMode: "premultiplied"
		}), this.canvasFormat = e, this.outputMode = "standard";
	}
	configure(e = {}) {
		if (!this.available || !this.context || !this.device) return !1;
		let t = e.preferHdr !== !1;
		if (this.outputMode !== "unconfigured" && this.preferHdr === t) return !0;
		if (this._resetConfigurationDiagnostics(), t) {
			this._setDiagnosticStage("extendedConfigure", "pending");
			try {
				return this._configureExtended(), this._setDiagnosticStage("extendedConfigure", "succeeded"), this._setDiagnosticStage("standardConfigure", "skipped"), this.preferHdr = t, !0;
			} catch (e) {
				this._failDiagnosticStage("extendedConfigure", "extended-configure-failed", e);
			}
		} else this._setDiagnosticStage("extendedConfigure", "skipped");
		this._setDiagnosticStage("standardConfigure", "pending");
		try {
			return this._configureStandard(), this._setDiagnosticStage("standardConfigure", "succeeded"), this.preferHdr = t, !0;
		} catch (e) {
			return this.outputMode = "unconfigured", this.canvasFormat = null, this.preferHdr = null, this.failure = e, this._failDiagnosticStage("standardConfigure", "standard-configure-failed", e), !1;
		}
	}
	unconfigure() {
		if (this.outputMode === "unconfigured" && this.canvasFormat === null && this.preferHdr === null) return !0;
		this._setDiagnosticStage("unconfigure", "pending");
		try {
			this.context?.unconfigure?.();
		} catch (e) {
			return this.failure = e, this._failDiagnosticStage("unconfigure", "unconfigure-failed", e), !1;
		}
		return this.outputMode = "unconfigured", this.canvasFormat = null, this.preferHdr = null, this._setDiagnosticStage("extendedConfigure", "idle"), this._setDiagnosticStage("standardConfigure", "idle"), this._setDiagnosticStage("unconfigure", "succeeded"), Vs.has(this._diagnosticFailureStage) && (this._diagnosticFailureStage = null), !0;
	}
	destroy() {
		if (this.status !== "destroyed") {
			this._setStatus("destroyed"), this.unconfigure();
			try {
				this.device?.destroy?.();
			} catch {}
			this.context = null, this.adapter = null, this.device = null, this.outputMode = "unconfigured", this.canvasFormat = null, this.preferHdr = null;
		}
	}
}, qs = "\nstruct GeometryUniforms\n{\n  displaySize: vec2f,\n  diskEmissionScale: f32,\n  ringEmissionScale: f32,\n  transparentOverlay: u32,\n}\n\n@group(0) @binding(0) var<uniform> geometry: GeometryUniforms;\n@group(0) @binding(1) var materialTexture: texture_2d<f32>;\n@group(0) @binding(2) var materialSampler: sampler;\n\nstruct GenericOutput\n{\n  @builtin(position) position: vec4f,\n  @location(0) color: vec3f,\n  @location(1) coverage: f32,\n}\n\nstruct TexturedOutput\n{\n  @builtin(position) position: vec4f,\n  @location(0) uv: vec2f,\n  @location(1) color: vec3f,\n  @location(2) particleAlpha: f32,\n  @location(3) coverageFactor: f32,\n}\n\nfn toClip(position: vec2f) -> vec4f\n{\n  let normalized = position / geometry.displaySize;\n  return vec4f(\n    normalized.x * 2.0 - 1.0,\n    1.0 - normalized.y * 2.0,\n    0.0,\n    1.0,\n  );\n}\n\n@vertex\nfn vertexGeneric(\n  @location(0) position: vec2f,\n  @location(1) color: vec3f,\n  @location(2) coverage: f32,\n) -> GenericOutput\n{\n  var output: GenericOutput;\n  output.position = toClip(position);\n  output.color = color;\n  output.coverage = coverage;\n  return output;\n}\n\n@fragment\nfn fragmentGeneric(input: GenericOutput) -> @location(0) vec4f\n{\n  let alpha = select(1.0, clamp(input.coverage, 0.0, 1.0),\n    geometry.transparentOverlay != 0u);\n  return vec4f(max(input.color, vec3f(0.0)), alpha);\n}\n\n@vertex\nfn vertexTextured(\n  @location(0) position: vec2f,\n  @location(1) uv: vec2f,\n  @location(2) color: vec3f,\n  @location(3) particleAlpha: f32,\n  @location(4) coverageFactor: f32,\n) -> TexturedOutput\n{\n  var output: TexturedOutput;\n  output.position = toClip(position);\n  output.uv = uv;\n  output.color = color;\n  output.particleAlpha = particleAlpha;\n  output.coverageFactor = coverageFactor;\n  return output;\n}\n\n@vertex\nfn vertexDisk(\n  @location(0) position: vec2f,\n  @location(1) uv: vec2f,\n  @location(2) color: vec3f,\n  @location(3) particleAlpha: f32,\n) -> TexturedOutput\n{\n  var output: TexturedOutput;\n  output.position = toClip(position);\n  output.uv = uv;\n  output.color = color;\n  output.particleAlpha = particleAlpha;\n  output.coverageFactor = 1.0;\n  return output;\n}\n\nfn sdTriangle(point: vec2f) -> f32\n{\n  let vertices = array<vec2f, 3>(\n    vec2f(-0.9609375, -0.7265625),\n    vec2f(0.9609375, -0.7265625),\n    vec2f(0.0, 0.9140625),\n  );\n  var minimumSquaredDistance = 1.0e20;\n  var inside = true;\n\n  for (var index = 0u; index < 3u; index++)\n  {\n    let start = vertices[index];\n    let end = vertices[(index + 1u) % 3u];\n    let edge = end - start;\n    let offset = point - start;\n    let progress = clamp(\n      dot(offset, edge) / max(dot(edge, edge), 1.0e-20),\n      0.0,\n      1.0,\n    );\n    let nearest = offset - edge * progress;\n\n    minimumSquaredDistance = min(\n      minimumSquaredDistance,\n      dot(nearest, nearest),\n    );\n    inside = inside && edge.x * offset.y - edge.y * offset.x >= 0.0;\n  }\n\n  return sqrt(minimumSquaredDistance) * select(1.0, -1.0, inside);\n}\n\nfn sdRoundedTriangle(point: vec2f, roundness: f32) -> f32\n{\n  if (roundness >= 1.0)\n  {\n    return length(point) - 1.0;\n  }\n\n  let triangleScale = max(1.0 - roundness, 0.000001);\n\n  // 缩小真实图集三角与圆盘的 Minkowski 和只磨圆角，仍保留直边。\n  return sdTriangle(point / triangleScale) *\n    triangleScale - roundness;\n}\n\n@fragment\nfn fragmentTriangle(input: TexturedOutput) -> @location(0) vec4f\n{\n  let roundness = clamp(input.coverageFactor, 0.0, 1.0);\n  let point = input.uv * 2.0 - 1.0;\n  let samplePoint = point / (1.0 + 1.16465 * roundness);\n  var sampleColor = textureSample(\n    materialTexture,\n    materialSampler,\n    samplePoint * 0.5 + 0.5,\n  );\n  let particleAlpha = clamp(input.particleAlpha, 0.0, 1.0);\n  let distance = sdRoundedTriangle(point, roundness);\n  // 导数必须在一致控制流中计算，否则 WebGPU 验证会拒绝该 Shader。\n  let footprint = max(fwidth(distance), 0.000001);\n  let roundedCoverage = 1.0 - smoothstep(-footprint, footprint, distance);\n  let textureSupport = clamp(sampleColor.a, 0.0, 1.0);\n  let supportedRgb = mix(vec3f(1.0), sampleColor.rgb, textureSupport);\n  let shapeRgb = mix(supportedRgb, vec3f(1.0), roundness);\n  let shapeAlpha = select(\n    sampleColor.a,\n    roundedCoverage,\n    roundness > 0.0,\n  );\n\n  sampleColor = vec4f(\n    select(sampleColor.rgb, shapeRgb, roundness > 0.0),\n    shapeAlpha,\n  );\n\n  let coverage = sampleColor.a * particleAlpha;\n  let emission = sampleColor.rgb * max(input.color, vec3f(0.0)) * coverage;\n  let alpha = select(1.0, coverage, geometry.transparentOverlay != 0u);\n  return vec4f(emission, alpha);\n}\n\n@fragment\nfn fragmentTrail(input: TexturedOutput) -> @location(0) vec4f\n{\n  let sampleColor = textureSample(materialTexture, materialSampler, input.uv);\n  let particleAlpha = clamp(input.particleAlpha, 0.0, 1.0);\n  let edgeDistance = min(input.uv.y, 1.0 - input.uv.y);\n  let footprint = max(fwidth(input.uv.y) * 0.5, 0.000001);\n  let geometryCoverage = select(\n    1.0,\n    smoothstep(0.0, footprint, edgeDistance),\n    geometry.transparentOverlay != 0u,\n  );\n  let coverage = sampleColor.a * particleAlpha *\n    clamp(input.coverageFactor, 0.0, 1.0) * geometryCoverage;\n  let emission = sampleColor.rgb * max(input.color, vec3f(0.0)) * particleAlpha;\n  let alpha = select(1.0, coverage, geometry.transparentOverlay != 0u);\n  return vec4f(emission, alpha);\n}\n\n@fragment\nfn fragmentDisk(input: TexturedOutput) -> @location(0) vec4f\n{\n  let sampleColor = textureSample(materialTexture, materialSampler, input.uv);\n  let textureAlpha = sampleColor.r;\n  let color = sampleColor.rgb * max(input.color, vec3f(0.0)) *\n    textureAlpha * max(geometry.diskEmissionScale, 0.0);\n  let alpha = textureAlpha * clamp(input.particleAlpha, 0.0, 1.0);\n  return vec4f(color, clamp(alpha, 0.0, 1.0));\n}\n\nstruct RingOutput\n{\n  @builtin(position) position: vec4f,\n  @location(0) uv: vec2f,\n  @location(1) color: vec3f,\n  @location(2) dissolveThreshold: f32,\n  @location(3) coverageOpacity: f32,\n}\n\n@vertex\nfn vertexRing(\n  @location(0) position: vec2f,\n  @location(1) uv: vec2f,\n  @location(2) color: vec3f,\n  @location(3) dissolveThreshold: f32,\n  @location(4) coverageOpacity: f32,\n) -> RingOutput\n{\n  var output: RingOutput;\n  output.position = toClip(position);\n  output.uv = uv;\n  output.color = color;\n  output.dissolveThreshold = dissolveThreshold;\n  output.coverageOpacity = coverageOpacity;\n  return output;\n}\n\n@fragment\nfn fragmentRing(input: RingOutput) -> @location(0) vec4f\n{\n  let textureAlpha = textureSample(\n    materialTexture,\n    materialSampler,\n    input.uv,\n  ).r;\n\n  if (textureAlpha < input.dissolveThreshold)\n  {\n    discard;\n  }\n\n  let alpha = clamp(textureAlpha, 0.0, 1.0);\n  let color = max(input.color, vec3f(0.0)) *\n    max(geometry.ringEmissionScale, 0.0);\n\n  if (geometry.transparentOverlay != 0u)\n  {\n    return vec4f(color * alpha, alpha * clamp(input.coverageOpacity, 0.0, 1.0));\n  }\n\n  return vec4f(color, alpha);\n}\n", Js = "\nstruct PassUniforms\n{\n  texelSize: vec2f,\n  backgroundUvScale: vec2f,\n  sampleScale: f32,\n  threshold: f32,\n  softKnee: f32,\n  clampMax: f32,\n  intensity: f32,\n  overlayAlphaLimit: f32,\n  opacity: f32,\n  hasScene: u32,\n  hasBackground: u32,\n  transparentOverlay: u32,\n  visualMaxAlpha: u32,\n  brightUnknownBackground: u32,\n  hostAdditive: u32,\n  extendedOutput: u32,\n  hdrPeak: f32,\n  hdrWhiteCore: f32,\n  hdrWhiteStart: f32,\n  hdrWhiteEnd: f32,\n  hdrBrightness: f32,\n  hdrColorPreservation: f32,\n}\n\n@group(0) @binding(0) var<uniform> params: PassUniforms;\n@group(0) @binding(1) var linearSampler: sampler;\n@group(0) @binding(2) var source0: texture_2d<f32>;\n@group(0) @binding(3) var source1: texture_2d<f32>;\n@group(0) @binding(4) var source2: texture_2d<f32>;\n@group(0) @binding(5) var source3: texture_2d<f32>;\n\nstruct FullscreenOutput\n{\n  @builtin(position) position: vec4f,\n  @location(0) uv: vec2f,\n}\n\n@vertex\nfn vertexFullscreen(@builtin(vertex_index) index: u32) -> FullscreenOutput\n{\n  var positions = array<vec2f, 3>(\n    vec2f(-1.0, -1.0),\n    vec2f(3.0, -1.0),\n    vec2f(-1.0, 3.0),\n  );\n  let position = positions[index];\n  var output: FullscreenOutput;\n  output.position = vec4f(position, 0.0, 1.0);\n  output.uv = vec2f(position.x * 0.5 + 0.5, 0.5 - position.y * 0.5);\n  return output;\n}\n\nfn sampleBox(source: texture_2d<f32>, uv: vec2f, offset: vec2f) -> vec4f\n{\n  return (\n    textureSampleLevel(source, linearSampler, uv + vec2f(-offset.x, -offset.y), 0.0) +\n    textureSampleLevel(source, linearSampler, uv + vec2f(offset.x, -offset.y), 0.0) +\n    textureSampleLevel(source, linearSampler, uv + vec2f(-offset.x, offset.y), 0.0) +\n    textureSampleLevel(source, linearSampler, uv + vec2f(offset.x, offset.y), 0.0)\n  ) * 0.25;\n}\n\n@fragment\nfn fragmentBackground(input: FullscreenOutput) -> @location(0) vec4f\n{\n  let uv = (input.uv - vec2f(0.5)) * params.backgroundUvScale + vec2f(0.5);\n  return vec4f(textureSampleLevel(source0, linearSampler, uv, 0.0).rgb, 1.0);\n}\n\n@fragment\nfn fragmentSceneOverlay(input: FullscreenOutput) -> @location(0) vec4f\n{\n  let scene = textureSampleLevel(source0, linearSampler, input.uv, 0.0);\n  let coverage = clamp(scene.a, 0.0, 1.0);\n  let capacity = select(\n    pow((coverage + 0.055) / 1.055, 2.4),\n    coverage / 12.92,\n    coverage <= 0.04045,\n  );\n  let maximumEnergy = max(max(scene.r, scene.g), scene.b);\n  let scale = min(1.0, capacity / max(maximumEnergy, 0.000001));\n  return vec4f(scene.rgb * scale, coverage);\n}\n\n@fragment\nfn fragmentPrefilter(input: FullscreenOutput) -> @location(0) vec4f\n{\n  let filtered = sampleBox(source0, input.uv, params.texelSize);\n  let color = min(filtered.rgb, vec3f(min(max(params.clampMax, 0.0), 65504.0)));\n  let brightness = max(max(color.r, color.g), color.b);\n\n  if (brightness <= 0.0)\n  {\n    return vec4f(0.0);\n  }\n\n  let threshold = max(0.0, params.threshold);\n  let knee = threshold * clamp(params.softKnee, 0.0, 1.0) + 0.00001;\n  var soft = clamp(brightness - threshold + knee, 0.0, knee * 2.0);\n  soft = soft * soft / (knee * 4.0);\n  let contribution = max(max(brightness - threshold, soft), 0.0);\n  return vec4f(color * contribution / max(brightness, 0.0001), contribution);\n}\n\n@fragment\nfn fragmentDownsample(input: FullscreenOutput) -> @location(0) vec4f\n{\n  return sampleBox(source0, input.uv, params.texelSize);\n}\n\n@fragment\nfn fragmentUpsample(input: FullscreenOutput) -> @location(0) vec4f\n{\n  let offset = params.texelSize * (params.sampleScale * 0.5);\n  let coarse = sampleBox(source0, input.uv, offset);\n  let fine = textureSampleLevel(source1, linearSampler, input.uv, 0.0);\n  return coarse + fine;\n}\n\nfn linearToExtendedSrgb(value: f32) -> f32\n{\n  let linear = max(value, 0.0);\n  return select(\n    1.055 * pow(linear, 1.0 / 2.4) - 0.055,\n    linear * 12.92,\n    linear <= 0.0031308,\n  );\n}\n\nfn linearToSrgb(value: f32) -> f32\n{\n  return min(linearToExtendedSrgb(value), 1.0);\n}\n\nfn linearToSrgb3(value: vec3f) -> vec3f\n{\n  return vec3f(\n    linearToSrgb(value.r),\n    linearToSrgb(value.g),\n    linearToSrgb(value.b),\n  );\n}\n\nfn linearToExtendedSrgb3(value: vec3f) -> vec3f\n{\n  return vec3f(\n    linearToExtendedSrgb(value.r),\n    linearToExtendedSrgb(value.g),\n    linearToExtendedSrgb(value.b),\n  );\n}\n\nfn mapExtendedHdrPresentation(linear: vec3f) -> vec3f\n{\n  let sdrBase = clamp(linear, vec3f(0.0), vec3f(1.0));\n  let excess = max(linear - sdrBase, vec3f(0.0));\n  let excessPeak = max(max(excess.r, excess.g), excess.b);\n\n  if (excessPeak <= 0.0)\n  {\n    return sdrBase;\n  }\n\n  let capacity = max(params.hdrPeak - 1.0, 0.0);\n  let mappedPeak = capacity * excessPeak /\n    max(capacity + excessPeak, 0.000001);\n  let coloredExtra = excess * mappedPeak / excessPeak;\n  let whiteStart = max(params.hdrWhiteStart, 0.0);\n  let whiteEnd = max(params.hdrWhiteEnd, whiteStart + 0.000001);\n  let whiteMix = smoothstep(whiteStart, whiteEnd, excessPeak) *\n    clamp(params.hdrWhiteCore, 0.0, 1.0);\n\n  return sdrBase + mix(coloredExtra, vec3f(mappedPeak), whiteMix);\n}\n\nfn solveOverlayAlpha(background: f32, desired: f32) -> f32\n{\n  if (desired > background)\n  {\n    return (desired - background) / max(1.0 - background, 0.000001);\n  }\n\n  if (desired < background)\n  {\n    return (background - desired) / max(background, 0.000001);\n  }\n\n  return 0.0;\n}\n\nfn preserveHdrEffectHue(\n  mapped: vec3f,\n  source: vec3f,\n  background: vec3f,\n) -> vec3f\n{\n  let mappedDelta = max(mapped - background, vec3f(0.0));\n  let sourceDelta = max(source - background, vec3f(0.0));\n  let sourcePeak = max(max(sourceDelta.r, sourceDelta.g), sourceDelta.b);\n  let targetPeak = max(max(mappedDelta.r, mappedDelta.g), mappedDelta.b);\n\n  if (sourcePeak <= 0.000001 || targetPeak <= 0.000001)\n  {\n    return mappedDelta;\n  }\n\n  // 峰值仍来自 HDR shoulder，只把高亮增量拉回原始线性 RGB 色度方向。\n  let preservedDelta = sourceDelta * targetPeak / sourcePeak;\n  return mix(\n    mappedDelta,\n    preservedDelta,\n    clamp(params.hdrColorPreservation, 0.0, 1.0),\n  );\n}\n\n@fragment\nfn fragmentFinal(input: FullscreenOutput) -> @location(0) vec4f\n{\n  let offset = params.texelSize * (params.sampleScale * 0.5);\n  let filteredBloom = sampleBox(source0, input.uv, offset);\n  let scene = select(\n    vec4f(0.0),\n    textureSampleLevel(source1, linearSampler, input.uv, 0.0),\n    params.hasScene != 0u,\n  );\n  let sceneEnergy = select(\n    vec4f(0.0),\n    textureSampleLevel(source2, linearSampler, input.uv, 0.0),\n    params.hasScene != 0u,\n  );\n  var sceneLinear = scene.rgb;\n\n  if (\n    params.transparentOverlay != 0u &&\n    params.visualMaxAlpha != 0u &&\n    params.hostAdditive == 0u &&\n    params.hasScene != 0u\n  )\n  {\n    sceneLinear = sceneEnergy.rgb;\n  }\n\n  let linear = sceneLinear + filteredBloom.rgb * max(0.0, params.intensity);\n  let sceneCoverage = select(0.0, clamp(scene.a, 0.0, 1.0), params.hasScene != 0u);\n  let bloomCoverage = linearToSrgb(\n    max(0.0, filteredBloom.a) * max(0.0, params.intensity),\n  );\n  let requestedCoverage = select(\n    sceneCoverage + bloomCoverage,\n    max(sceneCoverage, bloomCoverage),\n    params.visualMaxAlpha != 0u,\n  );\n\n  let backgroundUv = (input.uv - vec2f(0.5)) *\n    params.backgroundUvScale + vec2f(0.5);\n  let sampledBackground = textureSampleLevel(\n    source3,\n    linearSampler,\n    backgroundUv,\n    0.0,\n  ).rgb;\n  // Extended 输出需要独立展示映射；整体增益只放大背景上方的特效增量。\n  let mappedExtendedLinear = mapExtendedHdrPresentation(linear);\n  let presentationBackground = select(\n    vec3f(0.0),\n    sampledBackground,\n    params.hasBackground != 0u,\n  );\n  let extendedEffectDelta = preserveHdrEffectHue(\n    mappedExtendedLinear,\n    linear,\n    presentationBackground,\n  );\n  let extendedDisplayLinear = presentationBackground +\n    extendedEffectDelta *\n    clamp(params.hdrBrightness, 0.0, 32.0);\n  let extendedSrgb = linearToExtendedSrgb3(extendedDisplayLinear);\n\n  if (params.extendedOutput != 0u && params.hasBackground == 0u)\n  {\n    var alpha = clamp(\n      max(\n        requestedCoverage,\n        max(max(extendedSrgb.r, extendedSrgb.g), extendedSrgb.b),\n      ),\n      0.0,\n      1.0,\n    );\n\n    if (params.transparentOverlay != 0u && params.hostAdditive == 0u)\n    {\n      alpha = min(alpha, clamp(params.overlayAlphaLimit, 0.0, 1.0));\n    }\n\n    if (alpha <= 0.00001)\n    {\n      return vec4f(0.0);\n    }\n\n    // rgba16float Canvas 仍按 sRGB 编码解释；extended 只扩展可显示范围。\n    return vec4f(extendedSrgb, alpha);\n  }\n\n  let srgb = linearToSrgb3(linear);\n\n  if (params.extendedOutput != 0u && params.hasBackground != 0u)\n  {\n    let backgroundExtendedSrgb = linearToExtendedSrgb3(sampledBackground);\n    let difference = abs(extendedSrgb - backgroundExtendedSrgb);\n\n    if (max(max(difference.r, difference.g), difference.b) <= 0.00001)\n    {\n      return vec4f(0.0);\n    }\n\n    let channelAlpha = vec3f(\n      solveOverlayAlpha(backgroundExtendedSrgb.r, extendedSrgb.r),\n      solveOverlayAlpha(backgroundExtendedSrgb.g, extendedSrgb.g),\n      solveOverlayAlpha(backgroundExtendedSrgb.b, extendedSrgb.b),\n    );\n    let alpha = clamp(\n      max(max(channelAlpha.r, channelAlpha.g), channelAlpha.b),\n      0.0,\n      1.0,\n    );\n    let premultiplied = extendedSrgb -\n      backgroundExtendedSrgb * (1.0 - alpha);\n\n    // 在 Canvas 的 sRGB 编码域反解，避免 SDR 中间调在最终合成时变深。\n    return vec4f(max(premultiplied, vec3f(0.0)), alpha);\n  }\n\n  if (params.hasBackground != 0u)\n  {\n    let backgroundSrgb = linearToSrgb3(sampledBackground);\n    let difference = abs(srgb - backgroundSrgb);\n\n    if (max(max(difference.r, difference.g), difference.b) <= 0.00001)\n    {\n      return vec4f(0.0);\n    }\n\n    let channelAlpha = vec3f(\n      solveOverlayAlpha(backgroundSrgb.r, srgb.r),\n      solveOverlayAlpha(backgroundSrgb.g, srgb.g),\n      solveOverlayAlpha(backgroundSrgb.b, srgb.b),\n    );\n    let alpha = clamp(max(max(channelAlpha.r, channelAlpha.g), channelAlpha.b), 0.0, 1.0);\n    let premultiplied = srgb - backgroundSrgb * (1.0 - alpha);\n    return vec4f(clamp(premultiplied, vec3f(0.0), vec3f(alpha)), alpha);\n  }\n\n  if (params.transparentOverlay != 0u)\n  {\n    let capacity = min(requestedCoverage, 1.0);\n\n    if (params.hostAdditive != 0u)\n    {\n      let alpha = clamp(max(max(max(srgb.r, srgb.g), srgb.b), capacity), 0.0, 1.0);\n      return select(vec4f(srgb, alpha), vec4f(0.0), alpha <= 0.00001);\n    }\n\n    let alpha = min(capacity, clamp(params.overlayAlphaLimit, 0.0, 1.0));\n\n    if (alpha <= 0.00001)\n    {\n      return vec4f(0.0);\n    }\n\n    let maximumSrgb = max(max(srgb.r, srgb.g), srgb.b);\n    let scale = select(\n      min(1.0, alpha / max(capacity, 0.000001)),\n      min(1.0, alpha / max(maximumSrgb, 0.000001)),\n      params.visualMaxAlpha != 0u,\n    );\n    var premultiplied = srgb * scale;\n\n    if (params.brightUnknownBackground != 0u)\n    {\n      let safeOpacity = max(params.opacity, 0.000001);\n      let normalizedCoverage = clamp(alpha / safeOpacity, 0.0, 1.0);\n      let maximumPremultiplied = max(\n        max(premultiplied.r, premultiplied.g),\n        premultiplied.b,\n      );\n      let normalizedEnergy = maximumPremultiplied / safeOpacity;\n      let energyRatio = normalizedEnergy / max(normalizedCoverage, 0.000001);\n      let gate = smoothstep(0.25, 0.75, energyRatio) *\n        smoothstep(0.03125, 0.25, normalizedEnergy);\n\n      premultiplied = mix(\n        premultiplied,\n        vec3f(maximumPremultiplied),\n        0.35 * gate,\n      );\n    }\n\n    return vec4f(premultiplied, alpha);\n  }\n\n  let maximumSrgb = max(max(srgb.r, srgb.g), srgb.b);\n  let alpha = select(\n    maximumSrgb,\n    max(clamp(scene.a, 0.0, 1.0), maximumSrgb),\n    params.hasScene != 0u,\n  );\n  return select(vec4f(srgb, alpha), vec4f(0.0), maximumSrgb <= 0.00001 && alpha <= 0.00001);\n}\n", Ys = Float32Array.BYTES_PER_ELEMENT, Xs = 6, Zs = 8, Qs = 9, $s = 9, ec = 96, tc = 32;
function nc(e) {
	let t = new ArrayBuffer(e);
	return {
		data: t,
		floats: new Float32Array(t),
		integers: new Uint32Array(t)
	};
}
var rc = "rgba16float", ic = globalThis.GPUTextureUsage ?? {
	COPY_DST: 2,
	TEXTURE_BINDING: 4,
	RENDER_ATTACHMENT: 16
}, ac = globalThis.GPUBufferUsage ?? {
	COPY_DST: 8,
	INDEX: 16,
	VERTEX: 32,
	UNIFORM: 64
};
function oc(e, t, n) {
	return Math.max(t, Math.min(n, e));
}
function sc(e) {
	if (!e) return null;
	try {
		let t = e.naturalWidth ?? e.videoWidth ?? e.displayWidth ?? e.width, n = e.naturalHeight ?? e.videoHeight ?? e.displayHeight ?? e.height;
		if (Number.isFinite(t) && Number.isFinite(n) && t > 0 && n > 0) return {
			width: t,
			height: n
		};
	} catch {}
	return null;
}
function cc(e) {
	let t = 256;
	for (; t < e;) t *= 2;
	return t;
}
function lc(e) {
	e?.texture?.destroy?.();
}
function uc(e, t, n, r) {
	let i = e.createTexture({
		label: r,
		size: {
			width: t,
			height: n
		},
		format: rc,
		usage: ic.RENDER_ATTACHMENT | ic.TEXTURE_BINDING
	});
	try {
		return {
			width: t,
			height: n,
			texture: i,
			view: i.createView()
		};
	} catch (e) {
		throw i.destroy(), e;
	}
}
function dc(e, t, n, r, i, a) {
	let o = e.createTexture({
		label: a,
		size: {
			width: t,
			height: n
		},
		format: r,
		usage: ic.COPY_DST | ic.TEXTURE_BINDING
	}), s = r === "r8unorm" ? 1 : 4;
	try {
		e.queue.writeTexture({ texture: o }, i, {
			bytesPerRow: t * s,
			rowsPerImage: n
		}, {
			width: t,
			height: n
		});
	} catch (e) {
		throw o.destroy(), e;
	}
	return o;
}
function fc(e, t) {
	return {
		arrayStride: e * Ys,
		stepMode: "vertex",
		attributes: t.map(([e, t, n]) => ({
			shaderLocation: e,
			offset: t * Ys,
			format: n
		}))
	};
}
var pc = fc(Xs, [
	[
		0,
		0,
		"float32x2"
	],
	[
		1,
		2,
		"float32x3"
	],
	[
		2,
		5,
		"float32"
	]
]), mc = fc($s, [
	[
		0,
		0,
		"float32x2"
	],
	[
		1,
		2,
		"float32x2"
	],
	[
		2,
		4,
		"float32x3"
	],
	[
		3,
		7,
		"float32"
	],
	[
		4,
		8,
		"float32"
	]
]), hc = fc(Zs, [
	[
		0,
		0,
		"float32x2"
	],
	[
		1,
		2,
		"float32x2"
	],
	[
		2,
		4,
		"float32x3"
	],
	[
		3,
		7,
		"float32"
	]
]), gc = fc(Qs, [
	[
		0,
		0,
		"float32x2"
	],
	[
		1,
		2,
		"float32x2"
	],
	[
		2,
		4,
		"float32x3"
	],
	[
		3,
		7,
		"float32"
	],
	[
		4,
		8,
		"float32"
	]
]), _c = Object.freeze({
	color: {
		srcFactor: "one",
		dstFactor: "one",
		operation: "add"
	},
	alpha: {
		srcFactor: "one",
		dstFactor: "one-minus-src-alpha",
		operation: "add"
	}
}), vc = Object.freeze({
	color: {
		srcFactor: "one",
		dstFactor: "one",
		operation: "add"
	},
	alpha: {
		srcFactor: "zero",
		dstFactor: "one",
		operation: "add"
	}
}), yc = Object.freeze({
	color: {
		srcFactor: "one",
		dstFactor: "one-minus-src-alpha",
		operation: "add"
	},
	alpha: {
		srcFactor: "one",
		dstFactor: "one-minus-src-alpha",
		operation: "add"
	}
}), bc = Object.freeze({
	color: {
		srcFactor: "src-alpha",
		dstFactor: "one",
		operation: "add"
	},
	alpha: {
		srcFactor: "zero",
		dstFactor: "one",
		operation: "add"
	}
}), xc = class extends ds {
	constructor(e, t = {}) {
		super(e), this.status = "pending", this.deviceManager = new Ks(e, {
			gpu: t.gpu,
			onStateChange: (e, t) => {
				t === this.deviceManager && this._handleDeviceState(e, t);
			}
		}), this.onStateChange = typeof t.onStateChange == "function" ? t.onStateChange : null, this.preferHdr = t.preferHdr !== !1, this.device = null, this.context = null, this.geometryModule = null, this.fullscreenModule = null, this.sampler = null, this.geometryUniform = null, this.bloomGeometryUniform = null, this.backgroundUniform = null, this.prefilterUniform = null, this.finalUniform = null, this.vertexBuffers = {}, this.ringIndexBufferSize = 0, this.textures = {}, this.textureViews = /* @__PURE__ */ new WeakMap(), this.bindGroups = /* @__PURE__ */ new Map(), this.geometryUniformScratch = nc(tc), this.passUniformScratch = nc(ec), this.pipelines = null, this.finalPipeline = null, this.finalPipelineFormat = null, this.sceneBackgroundTexture = null, this.sceneBackgroundView = null, this.backgroundBindGroup = null, this.placeholderTexture = null, this.placeholderView = null, this.ready = this.deviceManager.ready.then((e) => e ? this._initializeWebGPU() : (this._handleDeviceState(this.deviceManager.status, this.deviceManager), !1));
	}
	get hdrOutput() {
		return this.deviceManager.hdrOutput;
	}
	setPreferHdr(e) {
		let t = e !== !1;
		return this.preferHdr !== t && (this.preferHdr = t, !0);
	}
	_setRendererStatus(e, t = null) {
		(this.status !== e || this.failure !== t) && (this.status = e, this.failure = t, this.onStateChange?.(e, this));
	}
	_handleDeviceState(e, t = this.deviceManager) {
		e === "lost" ? (this._deleteRingIndexBuffer(), this.bindGroups?.clear(), this.textureViews = /* @__PURE__ */ new WeakMap(), this.available = !1, this.contextLost = !0, this._setRendererStatus("lost", t.failure)) : e === "unavailable" && this._setRendererStatus("unavailable", t.failure);
	}
	_createUniformBuffer(e, t) {
		return this.device.createBuffer({
			label: e,
			size: t,
			usage: ac.UNIFORM | ac.COPY_DST
		});
	}
	_createGeometryPipeline(e, t, n, r) {
		return this.device.createRenderPipeline({
			layout: "auto",
			vertex: {
				module: this.geometryModule,
				entryPoint: e,
				buffers: [n]
			},
			fragment: {
				module: this.geometryModule,
				entryPoint: t,
				targets: [{
					format: rc,
					blend: r
				}]
			},
			primitive: { topology: "triangle-list" }
		});
	}
	_createFullscreenPipeline(e, t = rc) {
		return this.device.createRenderPipeline({
			layout: "auto",
			vertex: {
				module: this.fullscreenModule,
				entryPoint: "vertexFullscreen"
			},
			fragment: {
				module: this.fullscreenModule,
				entryPoint: e,
				targets: [{ format: t }]
			},
			primitive: { topology: "triangle-list" }
		});
	}
	async _initializeWebGPU() {
		if (this.status === "destroyed") return !1;
		try {
			this.device = this.deviceManager.device, this.context = this.deviceManager.context, this.maximumTextureSize = this.device.limits?.maxTextureDimension2D ?? 8192, this.maximumViewportWidth = this.maximumTextureSize, this.maximumViewportHeight = this.maximumTextureSize, this.geometryModule = this.device.createShaderModule({
				label: "BA Click FX WebGPU geometry",
				code: qs
			}), this.fullscreenModule = this.device.createShaderModule({
				label: "BA Click FX WebGPU fullscreen",
				code: Js
			});
			let e = (await Promise.all([this.geometryModule.getCompilationInfo?.(), this.fullscreenModule.getCompilationInfo?.()])).flatMap((e) => e?.messages?.filter((e) => e.type === "error") ?? []);
			if (e.length > 0) throw Error(e.map((e) => `${e.lineNum ?? "?"}:${e.linePos ?? "?"} ` + e.message).join("\n"));
			this.sampler = this.device.createSampler({
				magFilter: "linear",
				minFilter: "linear",
				addressModeU: "clamp-to-edge",
				addressModeV: "clamp-to-edge"
			}), this.geometryUniform = this._createUniformBuffer("BA Click FX geometry uniforms", tc), this.bloomGeometryUniform = this._createUniformBuffer("BA Click FX scaled bloom geometry uniforms", tc), this.backgroundUniform = this._createUniformBuffer("BA Click FX background uniforms", ec), this.prefilterUniform = this._createUniformBuffer("BA Click FX prefilter uniforms", ec), this.finalUniform = this._createUniformBuffer("BA Click FX final uniforms", ec), this._createMaterialTextures(), this.device.pushErrorScope?.("validation"), this._createPipelines();
			let t = await this.device.popErrorScope?.();
			if (t) throw t;
			return this.available = !0, this.contextLost = !1, this._setRendererStatus("ready"), this.sceneBackgroundSource !== null && this._uploadSceneBackground(), !0;
		} catch (e) {
			return console.warn("[BAClickFX] WebGPU 资源初始化失败:", e), this._deleteRingIndexBuffer(), this.available = !1, this._setRendererStatus("unavailable", e), !1;
		}
	}
	_createMaterialTextures() {
		this.textures.ring = dc(this.device, 256, 128, "r8unorm", li, "BA Click FX Ring3"), this.textures.circle = dc(this.device, 512, 512, "rgba8unorm-srgb", R, "BA Click FX Circle_01"), this.textures.triangle = dc(this.device, 128, 128, "rgba8unorm-srgb", z, "BA Click FX triangle"), this.textures.triangleOverlay = dc(this.device, 128, 128, "rgba8unorm-srgb", st, "BA Click FX triangle overlay"), this.textures.trail = dc(this.device, 512, 512, "rgba8unorm-srgb", aa, "BA Click FX Trail_03"), this.placeholderTexture = dc(this.device, 1, 1, "rgba8unorm", /* @__PURE__ */ new Uint8Array(4), "BA Click FX empty texture"), this.placeholderView = this.placeholderTexture.createView();
	}
	_createPipelines() {
		this.pipelines = {
			genericOverlay: this._createGeometryPipeline("vertexGeneric", "fragmentGeneric", pc, _c),
			genericScene: this._createGeometryPipeline("vertexGeneric", "fragmentGeneric", pc, vc),
			triangleOverlay: this._createGeometryPipeline("vertexTextured", "fragmentTriangle", mc, _c),
			triangleScene: this._createGeometryPipeline("vertexTextured", "fragmentTriangle", mc, vc),
			trailOverlay: this._createGeometryPipeline("vertexTextured", "fragmentTrail", mc, _c),
			trailScene: this._createGeometryPipeline("vertexTextured", "fragmentTrail", mc, vc),
			disk: this._createGeometryPipeline("vertexDisk", "fragmentDisk", hc, yc),
			ringOverlay: this._createGeometryPipeline("vertexRing", "fragmentRing", gc, _c),
			ringScene: this._createGeometryPipeline("vertexRing", "fragmentRing", gc, bc),
			background: this._createFullscreenPipeline("fragmentBackground"),
			sceneOverlay: this._createFullscreenPipeline("fragmentSceneOverlay"),
			prefilter: this._createFullscreenPipeline("fragmentPrefilter"),
			downsample: this._createFullscreenPipeline("fragmentDownsample"),
			upsample: this._createFullscreenPipeline("fragmentUpsample")
		};
	}
	_createPassUniform(e = {}) {
		let { data: t, floats: n, integers: r } = this.passUniformScratch;
		return n[0] = e.texelX ?? 1, n[1] = e.texelY ?? 1, n[2] = e.backgroundScaleX ?? 1, n[3] = e.backgroundScaleY ?? 1, n[4] = e.sampleScale ?? 1, n[5] = e.threshold ?? 0, n[6] = e.softKnee ?? 0, n[7] = e.clampMax ?? 65504, n[8] = e.intensity ?? 0, n[9] = e.overlayAlphaLimit ?? 1, n[10] = e.opacity ?? 1, r[11] = +!!e.hasScene, r[12] = +!!e.hasBackground, r[13] = +!!e.transparentOverlay, r[14] = +!!e.visualMaxAlpha, r[15] = +!!e.brightUnknownBackground, r[16] = +!!e.hostAdditive, r[17] = +!!e.extendedOutput, n[18] = e.hdrPeak ?? U.peak, n[19] = e.hdrWhiteCore ?? U.whiteCore, n[20] = e.hdrWhiteStart ?? U.whiteStart, n[21] = e.hdrWhiteEnd ?? U.whiteEnd, n[22] = e.hdrBrightness ?? U.brightness, n[23] = e.hdrColorPreservation ?? U.colorPreservation, t;
	}
	_getBackgroundUvScale() {
		if (this.sceneBackgroundWidth <= 0 || this.sceneBackgroundHeight <= 0) return [1, 1];
		let e = this.sceneBackgroundWidth / this.sceneBackgroundHeight, t = this.displayWidth / this.displayHeight;
		return e > t ? [t / e, 1] : [1, e / t];
	}
	_writeGeometryUniform(e, t, n = {}) {
		let { data: r, floats: i, integers: a } = this.geometryUniformScratch;
		i.fill(0), i[0] = this.displayWidth, i[1] = this.displayHeight, i[2] = Math.max(0, n.disk ?? 1), i[3] = Math.max(0, n.ring ?? 1), a[4] = +!!t, this.device.queue.writeBuffer(e, 0, r);
	}
	_ensureVertexBuffer(e, t, n, r) {
		if (n <= 0) return null;
		let i = n * r * Ys, a = this.vertexBuffers[e];
		if (!a || a.size < i) {
			a?.buffer?.destroy?.();
			let t = cc(i);
			a = {
				size: t,
				buffer: this.device.createBuffer({
					label: `BA Click FX ${e} vertices`,
					size: t,
					usage: ac.VERTEX | ac.COPY_DST
				})
			}, this.vertexBuffers[e] = a;
		}
		return this.device.queue.writeBuffer(a.buffer, 0, t.buffer, t.byteOffset, i), a.buffer;
	}
	_invalidateBindGroups(e) {
		if (e) for (let [t, n] of this.bindGroups) (n.pipeline === e || n.uniform === e || n.sources.includes(e)) && this.bindGroups.delete(t);
	}
	_deleteRingIndexBuffer() {
		this.ringIndexBuffer?.destroy?.(), this.ringIndexBuffer = null, this.ringIndexBufferSize = 0, this._ringUploadedIndexVersion = -1;
	}
	_ensureRingIndexBuffer() {
		if (this._prepareRingIndices(), this.ringIndexCount <= 0) return;
		let e = this.ringIndexCount * Uint32Array.BYTES_PER_ELEMENT;
		if (!this.ringIndexBuffer || this.ringIndexBufferSize < e) {
			this._deleteRingIndexBuffer();
			let t = cc(e);
			this.ringIndexBuffer = this.device.createBuffer({
				label: "BA Click FX ring indices",
				size: t,
				usage: ac.INDEX | ac.COPY_DST
			}), this.ringIndexBufferSize = t;
		}
		this._ringUploadedIndexVersion !== this._ringIndexVersion && (this.device.queue.writeBuffer(this.ringIndexBuffer, 0, this.ringIndexData.buffer, this.ringIndexData.byteOffset, e), this._ringUploadedIndexVersion = this._ringIndexVersion);
	}
	_getBindGroup(e, t, n, r, i = !1) {
		let a = this.bindGroups.get(e);
		if (a && a.pipeline === t && a.uniform === n && a.sampler === this.sampler && a.sources.length === r.length && a.sources.every((e, t) => e === r[t])) return a.group;
		let o = [];
		n && o.push({
			binding: 0,
			resource: { buffer: n }
		}), i || o.push({
			binding: 1,
			resource: this.sampler
		});
		for (let e = 0; e < r.length; e++) o.push({
			binding: e + (i ? 1 : 2),
			resource: r[e]
		});
		i && r.length > 0 && o.push({
			binding: 2,
			resource: this.sampler
		});
		let s = this.device.createBindGroup({
			layout: t.getBindGroupLayout(0),
			entries: o
		});
		return this.bindGroups.set(e, {
			pipeline: t,
			uniform: n,
			sampler: this.sampler,
			sources: r,
			group: s
		}), s;
	}
	_createGeometryBindGroup(e, t, n, r = null) {
		let i = r && this.textureViews.get(r);
		return r && !i && (i = r.createView(), this.textureViews.set(r, i)), this._getBindGroup(e, t, n, i ? [i] : [], !0);
	}
	_drawBatch(e, t, n, r, i, a = null) {
		i <= 0 || (e.setPipeline(t), e.setBindGroup(0, this._createGeometryBindGroup(`${n === this.bloomGeometryUniform ? "bloom" : "scene"}:${r}`, t, n, a)), e.setVertexBuffer(0, this.vertexBuffers[r].buffer), r === "ring" ? (e.setIndexBuffer(this.ringIndexBuffer, "uint32"), e.drawIndexed(this.ringIndexCount)) : e.draw(i));
	}
	_drawGeometry(e, t, n, r = {}) {
		this._writeGeometryUniform(t, n, r), this._drawBatch(e, this.pipelines.disk, t, "disk", this.sceneDiskVertexCount, this.textures.circle), this._drawBatch(e, n ? this.pipelines.trailOverlay : this.pipelines.trailScene, t, "trail", this.trailVertexCount, this.textures.trail), this._drawBatch(e, n ? this.pipelines.genericOverlay : this.pipelines.genericScene, t, "generic", this.vertexCount), this._drawBatch(e, n ? this.pipelines.ringOverlay : this.pipelines.ringScene, t, "ring", this.ringVertexCount, this.textures.ring), this._drawBatch(e, n ? this.pipelines.triangleOverlay : this.pipelines.triangleScene, t, "triangle", this.triangleVertexCount, n ? this.textures.triangleOverlay : this.textures.triangle);
	}
	_createFullscreenBindGroup(e, t, n, r, i = null, a = null, o = null) {
		let s = [
			r,
			i,
			a,
			o
		], c = s.findIndex((e) => !e);
		return c >= 0 && (s.length = c), this._getBindGroup(e, t, n, s);
	}
	_drawFullscreen(e, t, n, r, i, a) {
		let o = e.beginRenderPass({
			label: a,
			colorAttachments: [{
				view: n,
				loadOp: "clear",
				storeOp: "store",
				clearValue: {
					r: 0,
					g: 0,
					b: 0,
					a: 0
				}
			}]
		});
		o.setPipeline(t), o.setBindGroup(0, this._createFullscreenBindGroup(a, t, r, ...i)), o.draw(3), o.end();
	}
	_drawBackground(e) {
		if (!this.sceneBackgroundView) return !1;
		let [t, n] = this._getBackgroundUvScale(), r = this._createPassUniform({
			backgroundScaleX: t,
			backgroundScaleY: n
		});
		return this.device.queue.writeBuffer(this.backgroundUniform, 0, r), e.setPipeline(this.pipelines.background), e.setBindGroup(0, this._createFullscreenBindGroup("background", this.pipelines.background, this.backgroundUniform, this.sceneBackgroundView)), e.draw(3), !0;
	}
	_renderGeometryTarget(e, t, n, r, i = {}) {
		let a = e.beginRenderPass({
			label: "BA Click FX WebGPU scene",
			colorAttachments: [{
				view: t.view,
				loadOp: "clear",
				storeOp: "store",
				clearValue: {
					r: 0,
					g: 0,
					b: 0,
					a: 0
				}
			}]
		}), o = this._drawBackground(a);
		return this._drawGeometry(a, n, r.outputCompositing === "browser-overlay", i), a.end(), o;
	}
	_deleteTargets() {
		this.bindGroups.clear(), lc(this.sourceTarget), lc(this.bloomSourceTarget), lc(this.sceneOverlayTarget);
		for (let e of this.levels) lc(e.down), lc(e.up), e.downUniform?.destroy?.(), e.upUniform?.destroy?.();
		this.sourceTarget = null, this.bloomSourceTarget = null, this.sceneOverlayTarget = null, this.levels = [], this.stats.levelCount = 0, this.stats.bloomPixels = 0;
	}
	_allocateTargets(e = {}, t = !1) {
		this.idleFrameResourcesReleased = !1;
		try {
			t || (this._deleteTargets(), this.sourceTarget = uc(this.device, this.sourceWidth, this.sourceHeight, "BA Click FX WebGPU scene target")), e.coverage !== !1 && !this.sceneOverlayTarget && (this.sceneOverlayTarget = uc(this.device, this.sourceWidth, this.sourceHeight, "BA Click FX WebGPU scene overlay"));
			let n = this.width, r = this.height, i = fs(this.sourceWidth, this.sourceHeight, this.resolutionScale, this.diffusion);
			this.sampleScale = i.sampleScale;
			let a = e.bloom !== !1 && this.levels.length === 0;
			for (let e = 0; a && e < i.levelCount; e++) {
				let t = {
					width: n,
					height: r,
					down: null,
					up: null,
					downUniform: null,
					upUniform: null
				};
				if (this.levels.push(t), t.down = uc(this.device, n, r, `BA Click FX WebGPU bloom down ${e}`), t.up = e === i.levelCount - 1 ? null : uc(this.device, n, r, `BA Click FX WebGPU bloom up ${e}`), t.downUniform = this._createUniformBuffer(`BA Click FX WebGPU down uniforms ${e}`, ec), t.upUniform = this._createUniformBuffer(`BA Click FX WebGPU up uniforms ${e}`, ec), n === 1 && r === 1) break;
				n = Math.max(1, n >> 1), r = Math.max(1, r >> 1);
			}
			return this.stats.levelCount = this.levels.length, this.stats.bloomPixels = this.levels.reduce((e, t) => e + t.width * t.height, 0), this._hasRequiredTargets(e);
		} catch (e) {
			return console.warn("[BAClickFX] WebGPU Scene 缓冲创建失败:", e), this._deleteTargets(), !1;
		}
	}
	_ensureFinalPipeline() {
		let e = this.deviceManager.canvasFormat;
		return this.finalPipeline && this.finalPipelineFormat === e ? !0 : (this._invalidateBindGroups(this.finalPipeline), this.finalPipeline = this._createFullscreenPipeline("fragmentFinal", e), this.finalPipelineFormat = e, !0);
	}
	resize(e, t, n, r, i, a = {}) {
		if (!this.available || this.contextLost) return !1;
		let o = Math.max(1, e), s = Math.max(1, t), c = oc(n, 1, 4), l = oc(r, .1, .75), u = Math.max(1, Math.round(o * c)), d = Math.max(1, Math.round(s * c)), f = Math.max(1, Math.floor(u * l)), p = Math.max(1, Math.floor(d * l)), m = oc(i, 0, 10);
		if (u > this.maximumTextureSize || d > this.maximumTextureSize) return !1;
		let h = fs(u, d, l, m), g = this._hasTargetLayout(u, d, f, p, h.levelCount, {
			coverage: !1,
			bloom: !1
		});
		return this.displayWidth = o, this.displayHeight = s, this.dpr = c, this.resolutionScale = l, this.diffusion = m, this.sourceWidth = u, this.sourceHeight = d, this.width = f, this.height = p, this.sampleScale = h.sampleScale, (this.canvas.width !== u || this.canvas.height !== d) && (this.canvas.width = u, this.canvas.height = d), this.deviceManager.configure({ preferHdr: this.preferHdr }) ? (this._ensureFinalPipeline(), g && this._hasRequiredTargets(a) ? !0 : this._allocateTargets(a, g)) : !1;
	}
	_uploadSceneBackground() {
		if (!this.available || !this.device || !this.sceneBackgroundSource || this.sceneBackgroundWidth <= 0 || this.sceneBackgroundHeight <= 0) return !1;
		let e = null;
		try {
			e = this.device.createTexture({
				label: "BA Click FX WebGPU compositing reference",
				size: {
					width: this.sceneBackgroundWidth,
					height: this.sceneBackgroundHeight
				},
				format: "rgba8unorm-srgb",
				usage: ic.COPY_DST | ic.TEXTURE_BINDING | ic.RENDER_ATTACHMENT
			}), this.device.queue.copyExternalImageToTexture({ source: this.sceneBackgroundSource }, { texture: e }, {
				width: this.sceneBackgroundWidth,
				height: this.sceneBackgroundHeight
			});
			let t = e.createView(), n = this.sceneBackgroundTexture;
			return this._invalidateBindGroups(this.sceneBackgroundView), this.sceneBackgroundTexture = e, this.sceneBackgroundView = t, n?.destroy?.(), !0;
		} catch (t) {
			return e?.destroy?.(), console.warn("[BAClickFX] WebGPU 合成参考上传失败:", t), !1;
		}
	}
	setCompositingReference(e, t = {}) {
		if (e === null) return this._invalidateBindGroups(this.sceneBackgroundView), this.sceneBackgroundTexture?.destroy?.(), this.sceneBackgroundTexture = null, this.sceneBackgroundView = null, this.sceneBackgroundSource = null, this.sceneBackgroundWidth = 0, this.sceneBackgroundHeight = 0, !0;
		if (t.fit !== void 0 && t.fit !== "cover") return !1;
		let n = sc(e);
		if (!n) return !1;
		let r = {
			source: this.sceneBackgroundSource,
			width: this.sceneBackgroundWidth,
			height: this.sceneBackgroundHeight
		};
		return this.sceneBackgroundSource = e, this.sceneBackgroundWidth = n.width, this.sceneBackgroundHeight = n.height, !this.available || this._uploadSceneBackground() ? !0 : (this.sceneBackgroundSource = r.source, this.sceneBackgroundWidth = r.width, this.sceneBackgroundHeight = r.height, !1);
	}
	_ensureBloomSourceTarget() {
		return this.bloomSourceTarget?.width === this.sourceWidth && this.bloomSourceTarget?.height === this.sourceHeight || (this._invalidateBindGroups(this.bloomSourceTarget?.view), lc(this.bloomSourceTarget), this.bloomSourceTarget = uc(this.device, this.sourceWidth, this.sourceHeight, "BA Click FX WebGPU scaled bloom source"), !0);
	}
	renderScene(e = {}) {
		if (!this.available || this.contextLost || !this.sourceTarget) return !1;
		try {
			this._ensureVertexBuffer("disk", this.sceneDiskVertexData, this.sceneDiskVertexCount, Zs), this._ensureVertexBuffer("trail", this.trailVertexData, this.trailVertexCount, $s), this._ensureVertexBuffer("generic", this.vertexData, this.vertexCount, Xs), this._ensureVertexBuffer("ring", this.ringVertexData, this.ringVertexCount, Qs), this._ensureRingIndexBuffer(), this._ensureVertexBuffer("triangle", this.triangleVertexData, this.triangleVertexCount, $s);
			let t = this.device.createCommandEncoder({ label: "BA Click FX WebGPU scene commands" });
			this.sceneBackgroundFrameReady = this._renderGeometryTarget(t, this.sourceTarget, this.geometryUniform, e);
			let n = Math.max(0, e.diskEmissionScale ?? 1), r = Math.max(0, e.ringEmissionScale ?? 1);
			if (this.bloomSourceFrameReady = !1, e.bloomEnabled !== !1 && (n !== 1 || r !== 1) ? (this._ensureBloomSourceTarget(), this._renderGeometryTarget(t, this.bloomSourceTarget, this.bloomGeometryUniform, e, {
				disk: n,
				ring: r
			}), this.bloomSourceFrameReady = !0) : e.bloomEnabled !== !1 && (this._invalidateBindGroups(this.bloomSourceTarget?.view), lc(this.bloomSourceTarget), this.bloomSourceTarget = null), this.sceneOverlayFrameReady = !1, e.outputCompositing === "browser-overlay" && !K(e.hostCompositing)) {
				if (!this.sceneOverlayTarget && !this._allocateTargets({
					coverage: !0,
					bloom: !1
				}, !0)) return !1;
				this._drawFullscreen(t, this.pipelines.sceneOverlay, this.sceneOverlayTarget.view, null, [this.sourceTarget.view], "BA Click FX WebGPU scene coverage"), this.sceneOverlayFrameReady = !0;
			}
			return this.device.queue.submit([t.finish()]), this.sceneFrameReady = !0, this.stats.sceneVertexCount = this.vertexCount + this.triangleVertexCount + this.trailVertexCount, this.stats.sceneDiskVertexCount = this.sceneDiskVertexCount, this.stats.sceneRingVertexCount = this.ringIndexCount, this.stats.sceneTriangleVertexCount = this.triangleVertexCount, this.stats.sceneTrailVertexCount = this.trailVertexCount, !0;
		} catch (e) {
			return console.warn("[BAClickFX] WebGPU 清晰特效渲染失败:", e), this._deleteRingIndexBuffer(), this.available = !1, this._setRendererStatus("unavailable", e), !1;
		}
	}
	_renderBloomPasses(e, t) {
		let n = this.bloomSourceFrameReady ? this.bloomSourceTarget : this.sourceTarget, r = this.levels[0], i = this._createPassUniform({
			texelX: 1 / this.sourceWidth,
			texelY: 1 / this.sourceHeight,
			threshold: O(t.threshold),
			softKnee: oc(t.softKnee ?? 0, 0, 1),
			clampMax: k(t.clamp)
		});
		this.device.queue.writeBuffer(this.prefilterUniform, 0, i), this._drawFullscreen(e, this.pipelines.prefilter, r.down.view, this.prefilterUniform, [n.view], "BA Click FX WebGPU bloom prefilter");
		for (let t = 1; t < this.levels.length; t++) {
			let n = this.levels[t - 1], r = this.levels[t], i = this._createPassUniform({
				texelX: 1 / n.width,
				texelY: 1 / n.height
			});
			this.device.queue.writeBuffer(r.downUniform, 0, i), this._drawFullscreen(e, this.pipelines.downsample, r.down.view, r.downUniform, [n.down.view], `BA Click FX WebGPU bloom downsample ${t}`);
		}
		let a = this.levels.at(-1).down;
		for (let t = this.levels.length - 2; t >= 0; t--) {
			let n = this.levels[t], r = this.levels[t + 1], i = this._createPassUniform({
				texelX: 1 / r.width,
				texelY: 1 / r.height,
				sampleScale: this.sampleScale
			});
			this.device.queue.writeBuffer(n.upUniform, 0, i), this._drawFullscreen(e, this.pipelines.upsample, n.up.view, n.upUniform, [a.view, n.down.view], `BA Click FX WebGPU bloom upsample ${t}`), a = n.up;
		}
		return a;
	}
	render(e, t = {}) {
		if (!this.available || this.contextLost || !this.sourceTarget || !this.finalPipeline) return !1;
		try {
			let n = t.preserveCanvas === !0 && this.sceneFrameReady, r = this.device.createCommandEncoder({ label: "BA Click FX WebGPU bloom commands" }), i = D(e.intensity);
			if (i > 0 && this.levels.length === 0 && !this._allocateTargets({
				coverage: !1,
				bloom: !0
			}, !0)) return !1;
			let a = i === 0 ? {
				view: this.placeholderView,
				width: this.width,
				height: this.height
			} : this._renderBloomPasses(r, e), [o, s] = this._getBackgroundUvScale(), c = n && this.sceneBackgroundFrameReady, l = n && !c && e.outputCompositing === "browser-overlay" && !K(e.hostCompositing) && this.sceneOverlayFrameReady, u = this._createPassUniform({
				texelX: 1 / a.width,
				texelY: 1 / a.height,
				backgroundScaleX: o,
				backgroundScaleY: s,
				sampleScale: this.sampleScale,
				intensity: i,
				overlayAlphaLimit: oc(e.overlayAlphaLimit ?? 1, 0, 1),
				opacity: oc(e.opacity ?? 1, 0, 1),
				hasScene: n,
				hasBackground: c,
				transparentOverlay: e.outputCompositing === "browser-overlay",
				visualMaxAlpha: e.overlayAlphaPolicy === "visual-max",
				brightUnknownBackground: e.overlayColorCompensation === "bright-core",
				hostAdditive: K(e.hostCompositing),
				extendedOutput: this.hdrOutput,
				hdrPeak: e.webgpuHdrPeak,
				hdrBrightness: e.webgpuHdrBrightness,
				hdrColorPreservation: e.webgpuHdrColorPreservation,
				hdrWhiteCore: e.webgpuHdrWhiteCore,
				hdrWhiteStart: e.webgpuHdrWhiteStart,
				hdrWhiteEnd: e.webgpuHdrWhiteEnd
			});
			return this.device.queue.writeBuffer(this.finalUniform, 0, u), this._drawFullscreen(r, this.finalPipeline, this.context.getCurrentTexture().createView(), this.finalUniform, [
				a.view,
				n ? l ? this.sceneOverlayTarget.view : this.sourceTarget.view : this.placeholderView,
				n ? this.sourceTarget.view : this.placeholderView,
				c ? this.sceneBackgroundView : this.placeholderView
			], "BA Click FX WebGPU final"), this.device.queue.submit([r.finish()]), this.stats.vertexCount = this.vertexCount + this.triangleVertexCount + this.trailVertexCount, this.stats.diskVertexCount = this.sceneDiskVertexCount, this.stats.ringVertexCount = this.ringIndexCount, this.stats.triangleVertexCount = this.triangleVertexCount, this.stats.trailVertexCount = this.trailVertexCount, !0;
		} catch (e) {
			return console.warn("[BAClickFX] WebGPU Scene 渲染失败:", e), this.available = !1, this._setRendererStatus("unavailable", e), !1;
		}
	}
	clear() {
		if (this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.available && this.finalPipeline && this.deviceManager.outputMode !== "unconfigured") try {
			let e = this.device.createCommandEncoder();
			e.beginRenderPass({ colorAttachments: [{
				view: this.context.getCurrentTexture().createView(),
				loadOp: "clear",
				storeOp: "store",
				clearValue: {
					r: 0,
					g: 0,
					b: 0,
					a: 0
				}
			}] }).end(), this.device.queue.submit([e.finish()]);
		} catch {}
	}
	suspendPresentation() {
		return this.sceneFrameReady = !1, this.bloomSourceFrameReady = !1, this.sceneOverlayFrameReady = !1, this.sceneBackgroundFrameReady = !1, this.deviceManager.unconfigure();
	}
	releaseFrameResources({ preservePresentation: e = !1 } = {}) {
		let t = e ? !0 : this.suspendPresentation();
		return this._deleteTargets(), this.beginFrame(), this.idleFrameResourcesReleased = e, t;
	}
	_releaseGeometryResources() {
		for (let e of Object.values(this.vertexBuffers)) e.buffer?.destroy?.();
		this.vertexBuffers = {}, this._deleteRingIndexBuffer(), this._releaseGeometry();
	}
	destroy() {
		if (this.status !== "destroyed") {
			this._setRendererStatus("destroyed"), this._deleteTargets(), this._releaseGeometryResources(), this.textureViews = /* @__PURE__ */ new WeakMap(), this.geometryUniformScratch = null, this.passUniformScratch = null;
			for (let e of Object.values(this.textures)) e?.destroy?.();
			this.placeholderTexture?.destroy?.(), this.sceneBackgroundTexture?.destroy?.(), this.geometryUniform?.destroy?.(), this.bloomGeometryUniform?.destroy?.(), this.backgroundUniform?.destroy?.(), this.prefilterUniform?.destroy?.(), this.finalUniform?.destroy?.(), this.deviceManager.destroy(), this.available = !1, this.contextLost = !1, this.vertexCount = 0, this.sceneDiskVertexCount = 0, this.ringVertexCount = 0, this.triangleVertexCount = 0, this.trailVertexCount = 0;
		}
	}
}, Sc = class extends $a {
	_getGpuTargetNeeds() {
		return {
			coverage: this.config.outputCompositing === "browser-overlay" && !K(this._getEffectiveHostCompositing()),
			bloom: D(this.fxConfig.bloom.intensity) > 0
		};
	}
	_getRequestedEffectBackendState() {
		let e = on(this.config.effectBackend), t = _(this.canvas);
		if (e === "canvas2d" || !this.ownsCanvas && !t || this.ownsCanvas && !this.overlayParent) return "canvas2d";
		if (e === "webgpu" || e === "auto") {
			if (this.webgpuEffectVisible && this.webgpuEffectRenderer?.available) return "webgpu";
			if (!this.webgpuEffectUnavailable && (!this.webgpuEffectRenderer || this.webgpuEffectRenderer.status === "pending" || this.webgpuEffectRenderer.status === "ready")) return "pending";
		}
		return this.webglEffectVisible && this.webglEffectRenderer?.available ? "webgl2" : this.webglEffectUnavailable || this.webglEffectRenderer && (!this.webglEffectRenderer.available || this.webglEffectRenderer.contextLost) ? "canvas2d" : "pending";
	}
	_getRequestedBloomBackendState() {
		let e = cn(this.config.bloomBackend), t = this._resolveCanvasFallbackBloomBackend();
		if (this.webgpuEffectVisible && this.webgpuEffectRenderer?.available) return "webgpu";
		if (this.webglEffectVisible && this.webglEffectRenderer?.available) return "webgl2";
		if (e === "native") return "native";
		if (e === "software") return t;
		if (this.webglBloomRenderer) {
			let e = this.webglBloomRenderer;
			return e.available && (e.idleFrameResourcesReleased || (e._hasRequiredTargets?.(this._getGpuTargetNeeds()) ?? (e.sourceTarget && e.levels?.length > 0))) ? "webgl2" : t;
		}
		return this.webglBloomUnavailable || !this.ownsCanvas || !this.overlayParent ? t : "pending";
	}
	_setResolvedEffectBackend(e) {
		if (this.resolvedEffectBackend !== e && (this.resolvedEffectBackend = e, this._invalidateCanvasBoundsScope(), typeof CustomEvent == "function" && typeof this.canvas?.dispatchEvent == "function")) try {
			this.canvas.dispatchEvent(new CustomEvent(o, { detail: {
				requestedEffectBackend: this.config.effectBackend,
				resolvedEffectBackend: e
			} }));
		} catch {}
	}
	_setResolvedBloomBackend(e) {
		if (this.resolvedBloomBackend !== e && (this.resolvedBloomBackend = e, this._invalidateCanvasBoundsScope(), typeof CustomEvent == "function" && typeof this.canvas?.dispatchEvent == "function")) try {
			this.canvas.dispatchEvent(new CustomEvent(a, { detail: {
				requestedBloomBackend: this.config.bloomBackend,
				resolvedBloomBackend: e
			} }));
		} catch {}
	}
	_handleWebGPUEffectStateChange(e, t) {
		if (this.destroyed || e !== this.webgpuEffectRenderer) return;
		let n = on(this.config.effectBackend);
		if (t === "ready") {
			this.webgpuEffectUnavailable = !1, (n === "webgpu" || n === "auto") && (this._setResolvedEffectBackend("pending"), this._requestRender());
			return;
		}
		if (t !== "lost" && t !== "unavailable") return;
		let r = this.webgpuEffectVisible;
		if (this.webgpuEffectUnavailable = !0, this._setWebGPUEffectVisible(!1), r && (this.paused || !this.renderingFrame)) {
			let e = this._resolveCanvasFallbackBloomBackend();
			this._restoreCanvasOutputAfterContextLoss(e);
		} else this._setCanvasOutputVisible(!0);
		this._setResolvedEffectBackend(this._getRequestedEffectBackendState()), this._setResolvedBloomBackend(this._getRequestedBloomBackendState()), this._requestRender();
	}
	_ensureWebGPUEffectRenderer() {
		if (this.webgpuEffectRenderer) return this.webgpuEffectRenderer.setPreferHdr(this.config.webgpuPreferHdr), this.webgpuEffectRenderer.available;
		if (this.webgpuEffectUnavailable || this.ownsCanvas && !this.overlayParent || !this.ownsCanvas) return !1;
		let e = this.ownsCanvas ? y() : this.canvas;
		this.ownsCanvas && (b(e, !this.host && !this.config.isolatedCompositing, "2147483646", ""), e.style.display = "none", this.overlayParent.appendChild(e));
		let t = null;
		try {
			t = new xc(e, {
				preferHdr: this.config.webgpuPreferHdr,
				onStateChange: (e, t) => this._handleWebGPUEffectStateChange(t, e)
			});
			let n = this.compositingReferenceSource;
			if (n !== null && !t.setCompositingReference(n, { fit: this.compositingReferenceFit })) throw Error("WebGPU 无法接入当前合成参考");
		} catch (n) {
			return console.warn("[BAClickFX] WebGPU 创建失败:", n), this.webgpuEffectUnavailable = !0, t?.destroy(), this.ownsCanvas && e.remove(), !1;
		}
		return this.webgpuEffectCanvas = e, this.webgpuEffectRenderer = t, t.available;
	}
	_resizeWebGPUEffectRenderer() {
		return !!this.webgpuEffectRenderer?.resize(this.width, this.height, this.dpr, this.fxConfig.bloom.resolutionScale, this.fxConfig.bloom.diffusion, this._getGpuTargetNeeds());
	}
	_prepareWebGPUEffectBackend() {
		return this._ensureWebGPUEffectRenderer() && this._resizeWebGPUEffectRenderer() ? (this.resolvedEffectBackend !== "webgpu" && this._setResolvedEffectBackend("pending"), !0) : ((this.webgpuEffectRenderer?.status === "pending" || this.webgpuEffectRenderer?.status === "ready") && this._setResolvedEffectBackend("pending"), !1);
	}
	_prepareEffectBackend() {
		let e = on(this.config.effectBackend);
		if (e === "canvas2d") return this._setResolvedEffectBackend("canvas2d"), null;
		if (e === "webgpu" || e === "auto") {
			if (this._prepareWebGPUEffectBackend()) return "webgpu";
			if (!this.webgpuEffectUnavailable && this.webgpuEffectRenderer?.status === "pending") return null;
		}
		return this._prepareWebGLEffectBackend() ? "webgl2" : null;
	}
	_setWebGPUEffectVisible(e) {
		if (!e && this.webgpuEffectRenderer && !this.webgpuEffectRenderer.suspendPresentation()) {
			let e = this.webgpuEffectVisible;
			console.warn("[BAClickFX] WebGPU Canvas 暂停失败，已释放该 Renderer"), this._destroyWebGPUEffectRenderer(), this.webgpuEffectUnavailable = !1, e && this._requestCompositingMountRefresh();
			return;
		}
		if (!this.webgpuEffectCanvas) {
			let e = this.webgpuEffectVisible;
			this.webgpuEffectVisible = !1, e && this._requestCompositingMountRefresh();
			return;
		}
		this.webgpuEffectVisible !== e && (this.webgpuEffectVisible = e, this.webgpuEffectCanvas.style && (this.webgpuEffectCanvas.style.display = e ? "" : "none"), this._requestCompositingMountRefresh());
	}
	_destroyWebGPUEffectRenderer() {
		let e = this.webgpuEffectRenderer;
		this.webgpuEffectRenderer = null, this.ownsCanvas && this.webgpuEffectCanvas?.remove(), this.webgpuEffectCanvas = null, this.webgpuEffectVisible = !1, e?.destroy();
	}
	_handleWebGLContextLost() {
		if (this.destroyed || !this.webglBloomVisible) return;
		let e = this._resolveCanvasFallbackBloomBackend();
		this._setWebGLBloomVisible(!1), this.paused || !this.renderingFrame ? this._restoreCanvasOutputAfterContextLoss(e) : this._setResolvedBloomBackend(e), this._requestRender();
	}
	_handleWebGLContextRestored() {
		if (this.destroyed || (this.webglBloomRenderer?.available || (this._destroyWebGLBloomRenderer(), this.webglBloomUnavailable = !1), this.paused || !this._hasVisibleEffects() || on(this.config.effectBackend) !== "canvas2d")) return;
		let e = cn(this.config.bloomBackend);
		(e === "webgl2" || e === "auto") && (this._setResolvedBloomBackend("pending"), this._requestRender());
	}
	_handleWebGLEffectContextLost() {
		if (this.destroyed || !this.webglEffectVisible) return;
		this._setWebGLEffectVisible(!1), this._setResolvedEffectBackend("canvas2d");
		let e = this._resolveCanvasFallbackBloomBackend();
		this.paused || !this.renderingFrame ? this._restoreCanvasOutputAfterContextLoss(e) : (this._setResolvedBloomBackend(e), this._setCanvasOutputVisible(!0)), this._requestRender();
	}
	_handleWebGLEffectContextRestored() {
		this.destroyed || (this.webglEffectRenderer?.available || (this._destroyWebGLEffectRenderer(), this.webglEffectUnavailable = !1), !this.paused && this._hasVisibleEffects() && on(this.config.effectBackend) !== "canvas2d" && (this._setResolvedEffectBackend("pending"), this._requestRender()));
	}
	_ensureWebGLEffectRenderer() {
		if (this.webglEffectRenderer) return this.webglEffectRenderer.available;
		if (this.webglEffectUnavailable) return !1;
		let e = _(this.canvas);
		if (!this.ownsCanvas && !e || this.ownsCanvas && !this.overlayParent) return !1;
		let t = this.ownsCanvas ? y() : this.canvas;
		this.ownsCanvas && this.overlayParent && (b(t, !this.host && !this.config.isolatedCompositing, "2147483646", ""), t.style.display = "none", this.overlayParent.appendChild(t));
		let n = null;
		try {
			if (n = new Rs(t), !n.available) return this.webglEffectUnavailable = !0, n.destroy(), this.ownsCanvas && t.remove(), !1;
			let e = this.compositingReferenceSource;
			if (e !== null && !n.setCompositingReference(e, { fit: this.compositingReferenceFit })) return this.webglEffectUnavailable = !0, n.destroy(), this.ownsCanvas && t.remove(), !1;
		} catch (e) {
			return console.warn("[BAClickFX] 纯 WebGL2 创建失败:", e), this.webglEffectUnavailable = !0, n?.destroy(), this.ownsCanvas && t.remove(), !1;
		}
		return this.webglEffectCanvas = t, this.webglEffectRenderer = n, t.addEventListener?.("webglcontextlost", this._onWebGLEffectContextLost), t.addEventListener?.("webglcontextrestored", this._onWebGLEffectContextRestored), !0;
	}
	_resizeWebGLEffectRenderer() {
		return !!this.webglEffectRenderer?.resize(this.width, this.height, this.dpr, this.fxConfig.bloom.resolutionScale, this.fxConfig.bloom.diffusion, this._getGpuTargetNeeds());
	}
	_prepareWebGLEffectBackend() {
		if (on(this.config.effectBackend) === "canvas2d") return this._setResolvedEffectBackend("canvas2d"), !1;
		let e = this._ensureWebGLEffectRenderer() && this._resizeWebGLEffectRenderer();
		return e ? this.resolvedEffectBackend !== "webgl2" && this._setResolvedEffectBackend("pending") : this._setResolvedEffectBackend("canvas2d"), e;
	}
	_setWebGLEffectVisible(e) {
		if (!this.webglEffectCanvas) {
			let e = this.webglEffectVisible;
			this.webglEffectVisible = !1, e && this._requestCompositingMountRefresh();
			return;
		}
		this.webglEffectVisible !== e && (this.webglEffectVisible = e, this.webglEffectCanvas.style && (this.webglEffectCanvas.style.display = e ? "" : "none"), e || this.webglEffectRenderer?.clear(), this._requestCompositingMountRefresh());
	}
	_destroyWebGLEffectRenderer() {
		this.webglEffectCanvas?.removeEventListener?.("webglcontextlost", this._onWebGLEffectContextLost), this.webglEffectCanvas?.removeEventListener?.("webglcontextrestored", this._onWebGLEffectContextRestored), this.webglEffectRenderer?.destroy?.(), this.ownsCanvas && this.webglEffectCanvas?.remove?.(), this.webglEffectRenderer = null, this.webglEffectCanvas = null, this.webglEffectVisible = !1;
	}
	_handleCanvasSceneContextLost() {
		!this.destroyed && this.canvasSceneVisible && (this._setCanvasSceneVisible(!1), (this.paused || !this.renderingFrame) && this._restoreCanvasOutputAfterContextLoss("native"), this._requestRender());
	}
	_handleCanvasSceneContextRestored() {
		this.destroyed || (this.canvasSceneRenderer?.available || (this._destroyCanvasSceneRenderer(), this.canvasSceneUnavailable = !1), this._hasCompositingReference() && this._hasVisibleEffects() && this.resolvedEffectBackend === "canvas2d" && this.resolvedBloomBackend === "native" && this._requestRender());
	}
	_ensureCanvasSceneRenderer() {
		if (this.canvasSceneRenderer) return this.canvasSceneRenderer.available;
		if (this.canvasSceneUnavailable || !this.ownsCanvas || this.ownsCanvas && !this.overlayParent) return !1;
		let e = y();
		this.ownsCanvas && (b(e, !this.host && !this.config.isolatedCompositing, "2147483646", ""), e.style.display = "none", this.overlayParent.appendChild(e));
		let t = null;
		try {
			if (t = new Wo(e), !t.available) return this.canvasSceneUnavailable = !0, t.destroy(), e.remove?.(), !1;
			let n = this.compositingReferenceSource;
			if (n !== null && !t.setCompositingReference(n, { fit: this.compositingReferenceFit })) return this.canvasSceneUnavailable = !0, t.destroy(), e.remove?.(), !1;
		} catch (n) {
			return console.warn("[BAClickFX] Canvas Scene Final Pass 创建失败:", n), this.canvasSceneUnavailable = !0, t?.destroy(), e.remove?.(), !1;
		}
		return this.canvasSceneCanvas = e, this.canvasSceneRenderer = t, e.addEventListener?.("webglcontextlost", this._onCanvasSceneContextLost), e.addEventListener?.("webglcontextrestored", this._onCanvasSceneContextRestored), !0;
	}
	_resizeCanvasSceneRenderer() {
		return !!this.canvasSceneRenderer?.resize(this.width, this.height, this.dpr);
	}
	_prepareCanvasSceneBackend(e, t) {
		return e || t !== "native" || !this._hasCompositingReference() ? !1 : this._ensureCanvasSceneRenderer() && this._resizeCanvasSceneRenderer() && this.canvasSceneRenderer.hasSceneBackground;
	}
	_setCanvasSceneVisible(e) {
		if (!this.canvasSceneCanvas) {
			let e = this.canvasSceneVisible;
			this.canvasSceneVisible = !1, e && this._requestCompositingMountRefresh();
			return;
		}
		this.canvasSceneVisible !== e && (this.canvasSceneVisible = e, this.canvasSceneCanvas.style && (this.canvasSceneCanvas.style.display = e ? "" : "none"), e || this.canvasSceneRenderer?.clear(), this._requestCompositingMountRefresh());
	}
	_destroyCanvasSceneRenderer() {
		this._releaseNativeClickBloomSurface(), this.canvasSceneCanvas?.removeEventListener("webglcontextlost", this._onCanvasSceneContextLost), this.canvasSceneCanvas?.removeEventListener("webglcontextrestored", this._onCanvasSceneContextRestored), this.canvasSceneRenderer?.destroy(), this.canvasSceneCanvas?.remove?.(), this.canvasSceneRenderer = null, this.canvasSceneCanvas = null, this.canvasSceneVisible = !1;
	}
	_destroyWebGLBloomRenderer() {
		this.webglBloomCanvas?.removeEventListener("webglcontextlost", this._onWebGLContextLost), this.webglBloomCanvas?.removeEventListener("webglcontextrestored", this._onWebGLContextRestored), this.webglBloomRenderer?.destroy(), this.webglBloomCanvas?.remove(), this.webglBloomRenderer = null, this.webglBloomCanvas = null, this.webglBloomVisible = !1;
	}
	_ensureWebGLBloomRenderer() {
		if (this.webglBloomRenderer) return this.webglBloomRenderer.available;
		if (this.webglBloomUnavailable || !this.ownsCanvas || !this.overlayParent) return !1;
		let e = y();
		b(e, !this.host && !this.config.isolatedCompositing, "2147483646", ""), e.style.display = "none", this.overlayParent.appendChild(e);
		let t = null;
		try {
			if (t = new Rs(e), !t.available) return this.webglBloomUnavailable = !0, t.destroy(), e.remove(), !1;
			let n = this.compositingReferenceSource;
			if (n !== null && !t.setCompositingReference(n, { fit: this.compositingReferenceFit })) return this.webglBloomUnavailable = !0, t.destroy(), e.remove(), !1;
		} catch (n) {
			return console.warn("[BAClickFX] WebGL2 Bloom 创建失败，回退软件 Bloom:", n), this.webglBloomUnavailable = !0, t?.destroy(), e.remove(), !1;
		}
		return this.webglBloomCanvas = e, this.webglBloomRenderer = t, e.addEventListener("webglcontextlost", this._onWebGLContextLost), e.addEventListener("webglcontextrestored", this._onWebGLContextRestored), t.available;
	}
	_resizeWebGLBloomRenderer() {
		return !!this.webglBloomRenderer?.resize(this.width, this.height, this.dpr, this.fxConfig.bloom.resolutionScale, this.fxConfig.bloom.diffusion, this._getGpuTargetNeeds());
	}
	_resolveBloomBackend() {
		let e = cn(this.config.bloomBackend);
		return e === "native" ? "native" : e === "software" ? this.bloomRenderer.available ? "software" : "native" : this._ensureWebGLBloomRenderer() && this._resizeWebGLBloomRenderer() ? "webgl2" : "native";
	}
	_resolveCanvasFallbackBloomBackend() {
		return cn(this.config.bloomBackend) === "software" && this.bloomRenderer?.available ? "software" : "native";
	}
	_setWebGLBloomVisible(e) {
		if (!this.webglBloomCanvas) {
			let e = this.webglBloomVisible;
			this.webglBloomVisible = !1, e && this._requestCompositingMountRefresh();
			return;
		}
		let t = this.webglBloomVisible;
		!e && t && this._setCanvasOutputVisible(!0), this.webglBloomVisible !== e && (this.webglBloomVisible = e, this.webglBloomCanvas.style.display = e ? "" : "none", e || this.webglBloomRenderer?.clear(), this._requestCompositingMountRefresh());
	}
	_setCanvasOutputVisible(e) {
		if (!this.ownsCanvas) return;
		let t = e ? "" : "hidden";
		if (this.canvas.style.visibility = t, this.contrastCanvas) {
			let t = this.config.outputCompositing !== "browser-overlay" && this.config.lightBackgroundContrastAlpha > 0;
			this.contrastCanvas.style.visibility = e || t ? "" : "hidden";
		}
	}
	_invalidateSceneBackgroundOutputs() {
		this._setWebGPUEffectVisible(!1), this._setWebGLEffectVisible(!1), this._setWebGLBloomVisible(!1), this._setCanvasSceneVisible(!1), this.webglEffectRenderer?.clear(), this.webglBloomRenderer?.clear(), this.canvasSceneRenderer?.clear(), this.context && (this.context.save(), this.context.setTransform(this.dpr, 0, 0, this.dpr, 0, 0), this.context.clearRect(0, 0, this.width, this.height), this.context.restore()), this._clearLightBackgroundContrast(), this._setCanvasOutputVisible(!0);
	}
	_releaseBackendFrameResources() {
		for (let e of this.trailStrokes) w(e.trailFrameData);
		this._releaseSoftwareBloomFrame(), this._setWebGPUEffectVisible(!1), this._setWebGLEffectVisible(!1), this._setWebGLBloomVisible(!1), this._setCanvasSceneVisible(!1), this.webgpuEffectRenderer?.releaseFrameResources(), this.webglEffectRenderer?.releaseFrameResources(), this.webglBloomRenderer?.releaseFrameResources(), this.canvasSceneRenderer?.releaseFrameResources(), this._releaseNativeClickBloomSurface(), this._setCanvasOutputVisible(!0);
	}
	_releaseBloomBackendFrameResources() {
		for (let e of this.trailStrokes) w(e.trailFrameData);
		this._releaseSoftwareBloomFrame(), this._setWebGLBloomVisible(!1), this._setCanvasSceneVisible(!1), this.webglBloomRenderer?.releaseFrameResources(), this.canvasSceneRenderer?.releaseFrameResources(), this._releaseNativeClickBloomSurface(), !this.webglEffectVisible && !this.webgpuEffectVisible && this._setCanvasOutputVisible(!0);
	}
	_usesSoftwareBloom() {
		return this._resolveBloomBackend() === "software";
	}
	_releaseNativeClickBloomSurface() {
		this.nativeClickBloomSurface && (this.nativeClickBloomSurface.canvas.width = 0, this.nativeClickBloomSurface.canvas.height = 0, this.nativeClickBloomSurface = null);
	}
	_getBloomRenderer(e) {
		for (; this.bloomRenderers.length <= e;) this.bloomRenderers.push(new No(() => y()));
		return this.bloomRenderers[e];
	}
	_cancelSoftwareBloomRelease() {
		this.softwareBloomIdleTimer !== null && (clearTimeout(this.softwareBloomIdleTimer), this.softwareBloomIdleTimer = null);
	}
	_cancelGpuFrameRelease() {
		this.gpuFrameIdleTimer !== null && (clearTimeout(this.gpuFrameIdleTimer), this.gpuFrameIdleTimer = null);
	}
	_scheduleGpuFrameRelease() {
		let e = (e) => e && (e.sourceTarget || e._hasGeometryResources());
		if (this.destroyed || this.gpuFrameIdleTimer !== null || this._hasVisibleEffects() || ![
			this.webgpuEffectRenderer,
			this.webglEffectRenderer,
			this.webglBloomRenderer
		].some(e)) return;
		let t = setTimeout(() => {
			if (this.gpuFrameIdleTimer === t && (this.gpuFrameIdleTimer = null, !(this.destroyed || this._hasVisibleEffects()))) {
				if (this.renderingFrame) {
					this._scheduleGpuFrameRelease();
					return;
				}
				for (let t of [
					this.webgpuEffectRenderer,
					this.webglEffectRenderer,
					this.webglBloomRenderer
				]) e(t) && (t.releaseFrameResources({ preservePresentation: !0 }), t._releaseGeometryResources());
			}
		}, 3e4);
		this.gpuFrameIdleTimer = t;
	}
	_scheduleSoftwareBloomRelease() {
		if (this.destroyed || this.softwareBloomIdleTimer !== null || this._hasVisibleEffects() || !this.bloomRenderers.some((e) => e.sourceWidth > 0 && e.sourceCanvas.width > 0)) return;
		let e = setTimeout(() => {
			this.softwareBloomIdleTimer === e && (this.softwareBloomIdleTimer = null, !this.destroyed && !this.renderingFrame && !this._hasVisibleEffects() && this._releaseSoftwareBloomResources());
		}, 3e4);
		this.softwareBloomIdleTimer = e;
	}
	_releaseSoftwareBloomResources() {
		this._cancelSoftwareBloomRelease(), this._releaseSoftwareBloomFrame();
		for (let e of this.bloomRenderers) e.releaseFrameResources();
		for (let e of this.trailStrokes) w(e.trailFrameData);
		this.canvasBloomTransportCanvas && (this.canvasBloomTransportCanvas.width = 0, this.canvasBloomTransportCanvas.height = 0, this.canvasBloomTransportCanvas = null, this.canvasBloomTransportContext = null), this.canvasNativeSceneAlphaSnapshot = null;
	}
	_trimBloomRendererPool(e, t = 2) {
		let n = e === 0 ? 1 : Math.max(1, e + t);
		if (this.bloomRenderers.length <= n) return;
		let r = this.bloomRenderers.splice(n);
		for (let e of this.trailStrokes) w(e.trailFrameData);
		for (let e of r) e.destroy();
	}
}, Cc = class extends Sc {
	resize(e, t, n) {
		this._invalidateCanvasBoundsScope(), this._resize(e, t, n);
	}
	_resize(e, t, n) {
		if (this._invalidateCanvasBoundsScope(), this.destroyed) return;
		let r = this._getCanvasRect(), i = typeof window < "u" ? window.innerWidth : this.canvas?.width, a = typeof window < "u" ? window.innerHeight : this.canvas?.height, o = _(this.canvas), s = o ? this._offscreenDpr ?? 1 : typeof window < "u" ? window.devicePixelRatio : 1, c = l(r.width, l(i, 1)), u = l(r.height, l(a, 1)), d = l(e, c), f = l(t, u), p = l(n, l(s, 1));
		o && (this._offscreenDpr = p);
		let m = Math.min(p, this.config.maxDpr), h = Math.round(d * m), g = Math.round(f * m), v = [[this.canvas, this.context], [this.contrastCanvas, this.contrastContext]];
		if (!(this.width === d && this.height === f && this.dpr === m && v.every(([e]) => !e || e.width === h && e.height === g))) {
			this._releaseSoftwareBloomFrame(), this.width = d, this.height = f, this.dpr = m;
			for (let [e, t] of v) e && (e.width !== h && (e.width = h), e.height !== g && (e.height = g), t?.setTransform(m, 0, 0, m, 0, 0));
			this._requestRender();
		}
	}
	setPaused(e, t = {}) {
		if (this._invalidateCanvasBoundsScope(), this.destroyed) return;
		if (e === !0) {
			if (!this.paused) {
				let e = performance.now();
				this._advanceClickTime(e), this._advanceTrailTime(e), this.paused = !0, this.touchGestureStarts.clear(), this.touchPointerFilterResults.length = 0, this.closedShadowPointerDecisions = /* @__PURE__ */ new WeakMap(), this.activePointerId !== null && this._releaseActivePointer(), this.animationFrame !== null && (u(this.animationFrame), this.animationFrame = null), this.lastFrameTime = null, this.lastClickTimeSource = null, this.lastTrailTimeSource = null;
			}
			t?.clear === !0 && this.clear(), this._syncCanvasTextureOwner();
			return;
		}
		if (!this.paused) return;
		let n = performance.now();
		this.paused = !1, this.lastFrameTime = null, this.lastClickTimeSource = n, this.lastTrailTimeSource = n, this._hasVisibleEffects() ? this._requestRender() : this._flushCompositingMountRefresh();
	}
	clearTrail() {
		this._invalidateCanvasBoundsScope(), this._clearTrailStrokes(), this.currentTrailStroke = null, this.shards = this.shards.filter((e) => e.kind !== "trail"), this.trailShardCounts.clear(), this.lastInputSampleSourceTime = null, this.activeTrailOwnerId !== null && this.trailShardCounts.set(this.activeTrailOwnerId, 0), this._requestRender();
	}
	clear() {
		this._invalidateCanvasBoundsScope(), this._releaseSoftwareBloomFrame(), this.waves.length = 0, this.shards.length = 0, this._clearTrailStrokes(), this.currentTrailStroke = null, this.trailShardCounts.clear(), this.lastInputSampleSourceTime = null, this._trimBloomRendererPool(0, 0), this._releaseSoftwareBloomResources(), this._releaseCanvasTextureOwner(), this.context?.clearRect(0, 0, this.width, this.height), this.contrastContext?.clearRect(0, 0, this.width, this.height), this.webglBloomRenderer?.clear(), this.webgpuEffectRenderer?.clear(), this.webglEffectRenderer?.clear(), this.canvasSceneRenderer?.clear(), this._scheduleGpuFrameRelease(), this._flushCompositingMountRefresh();
	}
	destroy() {
		if (this._invalidateCanvasBoundsScope(), !this.destroyed) {
			this.destroyed = !0, this._cancelGpuFrameRelease(), this._gradientEnergyCache = null, this._softwareBloomConfigSignature = null, typeof window < "u" && window.removeEventListener("resize", this._onResize), this._detachDomPointerListeners(), typeof window < "u" && window.removeEventListener("blur", this._onBlur), this.resizeObserver?.disconnect(), this.animationFrame !== null && (u(this.animationFrame), this.animationFrame = null), this.clear();
			for (let e of this.bloomRenderers) e.destroy();
			this._destroyWebGLBloomRenderer(), this._destroyWebGPUEffectRenderer(), this._destroyWebGLEffectRenderer(), this._destroyCanvasSceneRenderer(), this.nativeTrailBloomSurface && (this.nativeTrailBloomSurface.canvas.width = 0, this.nativeTrailBloomSurface.canvas.height = 0, this.nativeTrailBloomSurface = null), this.canvasBloomTransportCanvas && (this.canvasBloomTransportCanvas.width = 0, this.canvasBloomTransportCanvas.height = 0, this.canvasBloomTransportCanvas = null, this.canvasBloomTransportContext = null), this.canvasNativeSceneAlphaSnapshot = null, this.ownsCanvas && (this.webglBloomCanvas?.remove(), this.contrastCanvas?.remove(), this.canvas.remove(), this.overlayRoot?.remove(), this.canvas.width = 0, this.canvas.height = 0, this.contrastCanvas && (this.contrastCanvas.width = 0, this.contrastCanvas.height = 0)), this.webglBloomCanvas = null, this.webglBloomVisible = !1, this.canvasSceneCanvas = null, this.canvasSceneVisible = !1, this.compositingReferenceSource = null, this.overlayParent = null, this.overlayMountParent = null, this.overlayRoot = null;
		}
	}
	_reportBuildError(e, t = null) {}
}, wc = new Map(tn.map((e) => [e.path, e]));
function Tc(e) {
	return typeof e == "object" && !!e && !Array.isArray(e);
}
function Ec(e) {
	return structuredClone(e);
}
function Dc(e, t, n) {
	let r = t.split("."), i = e;
	for (let e = 0; e < r.length - 1; e++) {
		let t = r[e];
		Tc(i[t]) || (i[t] = {}), i = i[t];
	}
	i[r[r.length - 1]] = n;
}
function Oc(e, t, n, r = {}) {
	return {
		path: e,
		value: t,
		reason: n,
		...r
	};
}
function kc(e, t) {
	if (!e) return null;
	if (e.type === "number") {
		if (typeof t != "number") return "invalid-type";
		if (!Number.isFinite(t)) return "non-finite-number";
		let n = Number.isFinite(e.min) && t < e.min, r = Number.isFinite(e.max) && t > e.max;
		return n || r ? "out-of-range" : null;
	}
	return typeof t == "boolean" ? null : "invalid-type";
}
function Ac(e, t, n) {
	let r = n, i = e, a = t, o = [];
	for (; r < 2;) {
		let e = nn.find((e) => e.fromVersion === r);
		if (!e || e.toVersion <= r) return {
			error: "missing-migration",
			path: i,
			normalized: o
		};
		for (let t of e.changes) if (t.kind === "rename" && i === t.from && (o.push({
			path: i,
			from: i,
			to: t.to,
			reason: "renamed"
		}), i = t.to), t.kind === "replace" && i === t.from) {
			let e = kc(t.source, a);
			if (e) return {
				error: e,
				path: i,
				normalized: o
			};
			o.push({
				path: i,
				from: i,
				to: t.to,
				reason: "renamed"
			}), i = t.to, o.push({
				path: i,
				from: a,
				to: t.value,
				reason: "defaulted"
			}), a = t.value;
		}
		r = e.toVersion;
	}
	return {
		error: null,
		path: i,
		value: a,
		normalized: o
	};
}
function jc(e, t, n) {
	if (e.type === "boolean") {
		if (typeof n == "boolean") return {
			accepted: !0,
			normalized: [],
			value: n
		};
		if (typeof n == "number" && Number.isFinite(n)) {
			let e = !!n;
			return {
				accepted: !0,
				normalized: [{
					path: t,
					from: n,
					to: e,
					reason: "boolean-coercion"
				}],
				value: e
			};
		}
		return {
			accepted: !1,
			reason: typeof n == "number" ? "non-finite-number" : "invalid-type"
		};
	}
	if (e.type !== "number" || typeof n != "number") return {
		accepted: !1,
		reason: "invalid-type"
	};
	if (!Number.isFinite(n)) return {
		accepted: !1,
		reason: "non-finite-number"
	};
	let r = Math.min(e.max, Math.max(e.min, n));
	return r === n ? {
		accepted: !0,
		normalized: [],
		value: n
	} : {
		accepted: !0,
		normalized: [{
			path: t,
			from: n,
			to: r,
			reason: "clamped"
		}],
		value: r
	};
}
function Mc(e, t, n, r, i, a) {
	return {
		applied: t,
		normalized: n,
		rejected: r,
		committed: i,
		schemaVersion: 2,
		nextConfig: i ? a : Ec(e)
	};
}
function Nc(e, { baseline: t, reset: n = !1, resetBaseline: r = t, strict: i = !1, schemaVersion: a = 2 } = {}) {
	if (!Tc(t)) throw TypeError("baseline must be a configuration object");
	if (n && !Tc(r)) throw TypeError("resetBaseline must be a configuration object");
	let o = [], s = [], c = [];
	if (!Number.isInteger(a) || a < 0 || a > 2) return c.push(Oc("$schemaVersion", a, "unsupported-schema-version")), Mc(t, o, s, c, !1, t);
	if (!Tc(e)) return c.push(Oc("$patch", e, "invalid-patch")), Mc(t, o, s, c, !1, t);
	let l = [];
	for (let [t, n] of Object.entries(e)) {
		let e = Ac(t, n, a);
		if (e.error) {
			c.push(Oc(t, n, e.error));
			continue;
		}
		l.push({
			sourcePath: t,
			sourceValue: n,
			path: e.path,
			value: e.value,
			migrations: e.normalized
		});
	}
	let u = /* @__PURE__ */ new Map();
	for (let e of l) {
		let t = u.get(e.path) ?? [];
		t.push(e), u.set(e.path, t);
	}
	let d = [];
	for (let e of u.values()) {
		let t = e.find((e) => e.sourcePath === e.path) ?? e[0];
		d.push(t);
		for (let n of e) n !== t && c.push(Oc(n.sourcePath, n.sourceValue, n.migrations.length > 0 ? "migration-conflict" : "duplicate-path", { targetPath: n.path }));
	}
	d.sort((e, t) => (wc.get(e.path)?.order ?? Infinity) - (wc.get(t.path)?.order ?? Infinity) || e.sourcePath.localeCompare(t.sourcePath));
	for (let e of d) {
		let t = wc.get(e.path);
		if (!t) {
			c.push(Oc(e.sourcePath, e.sourceValue, "unknown-path"));
			continue;
		}
		let n = jc(t, e.path, e.value);
		if (!n.accepted) {
			c.push(Oc(e.sourcePath, e.sourceValue, n.reason));
			continue;
		}
		o.push({
			path: e.path,
			value: n.value
		}), s.push(...e.migrations, ...n.normalized);
	}
	if (i && c.length > 0) return Mc(t, [], s, c, !1, t);
	let f = n || o.length > 0, p = Ec(n ? r : t);
	for (let e of o) Dc(p, e.path, e.value);
	return Mc(t, o, s, c, f, p);
}
//#endregion
//#region src/engine-config.js
var Pc = class extends Cc {
	_createFxParamResetBaseline() {
		return structuredClone(W);
	}
	_commitFxParamConfig(e) {
		this._invalidateCanvasBoundsScope();
		for (let e of Object.keys(this.fxConfig)) delete this.fxConfig[e];
		Object.assign(this.fxConfig, e), this._gradientEnergyCache = /* @__PURE__ */ new WeakMap(), this._fxConfigVersion++, this._softwareBloomConfigSignature = null;
	}
	setThemeColor(e) {
		this.destroyed || (this._applyThemeColor(e), this._requestRender());
	}
	setThemeColorMode(e) {
		return this.destroyed || !Cn(e) ? !1 : (this.config.themeColorMode = e, this._gradientEnergyCache = /* @__PURE__ */ new WeakMap(), this._themeVersion++, this._relativeOklchTheme = e === "relative-oklch" ? Jn(this.config.themeColor) : null, this._requestRender(), !0);
	}
	setInputSamplingRate(e) {
		return this.destroyed || !un(e) ? !1 : (this.updateConfig({ inputSamplingRate: e }), !0);
	}
	updateConfig(e = {}) {
		if (this.destroyed) throw Error("BAClickFX 实例已销毁");
		if (kn(e, { fallback: this.config }), e.inputSource === "dom" && (typeof window > "u" || typeof document > "u")) throw TypeError("BAClickFX DOM 输入需要 window 和 document");
		let t = this.config.effectBackend, n = this.config.webgpuPreferHdr, r = this.config.bloomBackend, i = this.config.outputCompositing, a = this.config.hostCompositing, o = this.config.hostCompositingSurface, s = (an(e.effectBackend) ? e.effectBackend : this.config.effectBackend) === "canvas2d" ? "2d" : "webgl2", c = this._directOffscreenContextType === null || this._directOffscreenContextType === s;
		if (!c && e.effectBackend !== void 0) throw Error("BAClickFX 无法切换 OffscreenCanvas context 类型；请销毁实例并使用新的画布");
		let l = !1;
		if (ln(e.inputSource) && e.inputSource !== this.config.inputSource && (this._cancelPointer(), this.config.inputSource = e.inputSource, e.inputSource === "dom" ? this._attachDomPointerListeners() : this._detachDomPointerListeners()), un(e.inputSamplingRate) && e.inputSamplingRate !== this.config.inputSamplingRate && (this.config.inputSamplingRate = e.inputSamplingRate, this.lastInputSampleSourceTime = null), xn(e.clickTimeScale) && (this._advanceClickTime(), this.config.clickTimeScale = e.clickTimeScale), xn(e.trailTimeScale) && (this._advanceTrailTime(), this.config.trailTimeScale = e.trailTimeScale), Number.isFinite(e.scale) && (this.config.scale = Math.max(.01, e.scale)), Number.isFinite(e.opacity) && (this.config.opacity = p(e.opacity)), Cn(e.themeColorMode) && (this.config.themeColorMode = wn(e.themeColorMode, Gt)), (e.themeColor !== void 0 || Cn(e.themeColorMode)) && this._applyThemeColor(e.themeColor === void 0 ? this.config.themeColor : e.themeColor), dn(e.outputCompositing) && (l = l || e.outputCompositing !== this.config.outputCompositing, this.config.outputCompositing = e.outputCompositing), F(e.overlayAlphaPolicy)) {
			let t = fn(e.overlayAlphaPolicy, this.config.overlayAlphaPolicy);
			l = l || t !== this.config.overlayAlphaPolicy, this.config.overlayAlphaPolicy = t;
		}
		if (ne(e.overlayColorCompensation)) {
			let t = pn(e.overlayColorCompensation, this.config.overlayColorCompensation);
			l = l || t !== this.config.overlayColorCompensation, this.config.overlayColorCompensation = t;
		}
		if (Number.isFinite(e.overlayAlphaLimit)) {
			let t = hn(e.overlayAlphaLimit, this.config.overlayAlphaLimit);
			l = l || t !== this.config.overlayAlphaLimit, this.config.overlayAlphaLimit = t;
		}
		gn(e.hostCompositing) && (l = l || e.hostCompositing !== this.config.hostCompositing, this.config.hostCompositing = e.hostCompositing), vn(e.hostCompositingSurface) && (l = l || e.hostCompositingSurface !== this.config.hostCompositingSurface, this.config.hostCompositingSurface = e.hostCompositingSurface), typeof e.clickEnabled == "boolean" && (this.config.clickEnabled = e.clickEnabled), typeof e.trailEnabled == "boolean" && (this.config.trailEnabled = e.trailEnabled, e.trailEnabled || (this.activePointerSource === "hover" && this._releaseActivePointer(), this.clearTrail())), typeof e.trailAlways == "boolean" && (!e.trailAlways && this.activePointerSource === "hover" && this._releaseActivePointer(), this.config.trailAlways = e.trailAlways), an(e.effectBackend) && c && (this.config.effectBackend = e.effectBackend), typeof e.webgpuPreferHdr == "boolean" && (this.config.webgpuPreferHdr = e.webgpuPreferHdr), (e.webgpuHdrPeak !== void 0 || e.webgpuHdrBrightness !== void 0 || e.webgpuHdrColorPreservation !== void 0 || e.webgpuHdrWhiteCore !== void 0 || e.webgpuHdrWhiteStart !== void 0 || e.webgpuHdrWhiteEnd !== void 0) && Object.assign(this.config, Dn(e, this.config)), sn(e.bloomBackend) && (this.config.bloomBackend = e.bloomBackend);
		let u = n !== this.config.webgpuPreferHdr && (t === "webgpu" || t === "auto" || this.config.effectBackend === "webgpu" || this.config.effectBackend === "auto"), d = t !== this.config.effectBackend || u, f = r !== this.config.bloomBackend;
		if (d ? (u && this.webgpuEffectRenderer?.setPreferHdr(this.config.webgpuPreferHdr), t !== this.config.effectBackend && (this.config.effectBackend === "webgpu" || this.config.effectBackend === "auto") && (this.webgpuEffectRenderer?.status === "lost" || this.webgpuEffectRenderer?.status === "unavailable") && (this._destroyWebGPUEffectRenderer(), this.webgpuEffectUnavailable = !1), this._releaseBackendFrameResources(), this._setResolvedEffectBackend(this._getRequestedEffectBackendState()), this._setResolvedBloomBackend(this._getRequestedBloomBackendState())) : f && this.resolvedEffectBackend !== "webgl2" && this.resolvedEffectBackend !== "webgpu" && (this._releaseBloomBackendFrameResources(), this._setResolvedBloomBackend(this._getRequestedBloomBackendState())), Number.isFinite(e.lightBackgroundContrastAlpha) && (this.config.lightBackgroundContrastAlpha = p(e.lightBackgroundContrastAlpha)), typeof e.isolatedCompositing == "boolean") {
			let t = this.ownsCanvas ? e.isolatedCompositing : !1;
			t !== this.config.isolatedCompositing && (this.config.isolatedCompositing = t);
		}
		return i !== this.config.outputCompositing || a !== this.config.hostCompositing || o !== this.config.hostCompositingSurface ? this._requestCompositingMountRefresh() : typeof e.isolatedCompositing == "boolean" && this._applyCompositingMount(), l && this._releaseSoftwareBloomFrame(), Number.isFinite(e.maxDpr) && (this.config.maxDpr = Math.max(1, e.maxDpr), this._resize()), e.touchAction !== void 0 && (this.config.touchAction = e.touchAction, this.canvas.style && (this.canvas.style.touchAction = e.touchAction), this._syncTouchActionListeners()), this._requestRender(), this.getConfig();
	}
	setFxParams(e, t = {}) {
		if (this.destroyed) return {
			applied: [],
			normalized: [],
			rejected: [{
				path: "$instance",
				value: null,
				reason: "destroyed"
			}],
			committed: !1,
			schemaVersion: 2
		};
		let { nextConfig: n, ...r } = Nc(e, {
			baseline: this.fxConfig,
			reset: t.reset === !0,
			resetBaseline: this._createFxParamResetBaseline(),
			strict: t.strict === !0,
			schemaVersion: t.schemaVersion ?? 2
		});
		return r.committed && (this._commitFxParamConfig(n), this._requestRender()), r;
	}
	setFxParam(e, t) {
		let n = this.setFxParams({ [e]: t }, { strict: !0 });
		return n.committed && n.applied.length === 1;
	}
	setTriangleRoundness(e) {
		return this.setFxParam("shards.roundness", e);
	}
	getFxConfig() {
		return structuredClone(this.fxConfig);
	}
	resetFxConfig() {
		this.setFxParams({}, {
			reset: !0,
			strict: !0
		});
	}
}, Fc = class extends Pc {
	_spawnTrailShards(e, t, n, r, i) {
		let a = g(e, t), o = Math.max(1, this.fxConfig.shards.trailSpacing * n), s = o - this.trailDistanceSinceShard, c = this.currentTrailStroke?.ownerId ?? this.activeTrailOwnerId, l = Number.isFinite(c) ? this.trailShardCounts.get(c) ?? 0 : 0;
		for (; Number.isFinite(c) && s <= a && l < this.fxConfig.shards.maxCount;) {
			let u = a > 0 ? s / a : 0, d = h(e.x, t.x, u), f = h(e.y, t.y, u), p = gt(0, B);
			this.shards.push(Qa(d, f, p, "trail", n, this.fxConfig.shards, h(r, i, u), c)), l++, this.trailShardCounts.set(c, l), s += o;
		}
		this.trailDistanceSinceShard = (this.trailDistanceSinceShard + a) % o;
	}
	_spawnClick(e, t) {
		let n = this._getScale(), r = this._getClickInputTime();
		this.waves.push(new Xa(e, t, this.fxConfig, r));
		for (let i = 0; i < this.fxConfig.shards.clickCount; i++) this.shards.push(Qa(e, t, gt(0, B), "click", n, this.fxConfig.shards, r));
	}
	_getTrailFrameData(n, r) {
		let i = n.trailFrameCache, a = i && i.points === Y(n) && i.pointsVersion === n.pointsVersion && i.configVersion === this._fxConfigVersion && i.themeVersion === this._themeVersion && i.hueShift === e && i.relativeTheme === t ? n.trailFrameData : null;
		if (a) r !== null && (i.materialIntensity !== r || !a.materialReady) && (a = xa(Y(n), this.fxConfig.trail, r, !0, a), i.materialIntensity = r);
		else {
			var o;
			w(n.trailFrameData), a = xa(Y(n), this.fxConfig.trail, r, !0, null, n.trailWork), n.trailWork = a;
			let i = (o = a).frameCache ?? (o.frameCache = {});
			i.points = Y(n), i.pointsVersion = n.pointsVersion, i.configVersion = this._fxConfigVersion, i.themeVersion = this._themeVersion, i.hueShift = e, i.relativeTheme = t, i.materialIntensity = r, n.trailFrameCache = i;
		}
		return n.trailFrameData = a, a;
	}
	_clearTrailStrokes() {
		for (let e of this.trailStrokes) S(e), e.trailWork = null;
		this.trailStrokes.length = 0;
	}
	_updateTrail(e, t, n, r = !0, i = !1) {
		let a = this.fxConfig.trail.lifetimeMs;
		for (let t = this.trailStrokes.length - 1; t >= 0; t--) {
			let n = this.trailStrokes[t];
			if (Xr(n, e, a) && (S(n), n.renderPointCache.version = n.pointsVersion), Y(n).length >= 2) {
				let e = i ? null : this.fxConfig.bloom.trailEmission;
				this._getTrailFrameData(n, e);
			} else w(n.trailFrameData), n.trailFrameData = null, n.trailFrameCache = null, n.trailWork = null;
			!n.active && Y(n).length < 2 && this.trailStrokes.splice(t, 1);
		}
		r && this._drawCanvasTrails(t, n);
	}
	_updateWaves(e, t, n, r = !0) {
		for (let i = this.waves.length - 1; i >= 0; i--) {
			let a = this.waves[i];
			if (a.updateTo(e), a.dead) {
				this.waves.splice(i, 1);
				continue;
			}
			if (r) {
				let e = this._getCanvasOutputCompositing();
				a.drawBase(this.context, t, this._getEffectiveOpacity(), n, e, this.dpr, "none", this._getEffectiveOverlayAlphaLimit());
			}
		}
	}
	_updateShards(e, t, n, r = !0) {
		for (let i = this.shards.length - 1; i >= 0; i--) {
			let a = this.shards[i];
			if (a.kind === "trail" ? a.updateTo(t) : a.updateTo(e), a.dead) {
				this._releaseTrailShardOwner(a), this.shards.splice(i, 1);
				continue;
			}
			if (r) {
				let e = this._getCanvasOutputCompositing();
				a.draw(this.context, n, this._getEffectiveOpacity(), this.fxConfig, e, "none", this._getEffectiveOverlayAlphaLimit());
			}
		}
	}
	_hasVisibleEffects() {
		return this.waves.length > 0 || this.shards.length > 0 || this.trailStrokes.some((e) => ba(Y(e)));
	}
}, Ic = [
	76,
	255,
	255
], Lc = class extends Fc {
	_hasActiveCompositingReference() {
		return this.compositingReferenceSource === null ? !1 : this.webgpuEffectVisible && this.webgpuEffectRenderer?.hasSceneBackground === !0 || this.webglEffectVisible && this.webglEffectRenderer?.hasSceneBackground === !0 || this.webglBloomVisible && this.webglBloomRenderer?.hasSceneBackground === !0 || this.canvasSceneVisible && this.canvasSceneRenderer?.hasSceneBackground === !0;
	}
	_usesUnknownBrowserOverlay() {
		return this.config.outputCompositing === "browser-overlay" && !this._hasActiveCompositingReference();
	}
	_usesIndependentHostPayload() {
		return K(this._getEffectiveHostCompositing());
	}
	_getCanvasOutputCompositing() {
		return this._usesIndependentHostPayload() ? "host-additive" : this.config.outputCompositing;
	}
	_getOverlayColorCompensation() {
		return this._usesUnknownBrowserOverlay() && !this._usesIndependentHostPayload() ? this.config.overlayColorCompensation : "none";
	}
	_getOverlayAlphaPolicy() {
		return this._usesUnknownBrowserOverlay() && !this._usesIndependentHostPayload() ? this.config.overlayAlphaPolicy : "coverage";
	}
	_getEffectiveOpacity() {
		return this.config.opacity;
	}
	_getEffectiveOverlayAlphaLimit() {
		return !this._usesUnknownBrowserOverlay() || this._usesIndependentHostPayload() ? this.config.overlayAlphaLimit : this.config.overlayAlphaLimit * (this._relativeOklchTheme?.coverageScale ?? 1);
	}
	_beginCanvasTextureFrame() {
		let e = this._canvasTextureOwner ?? (this._canvasTextureOwner = {
			closed: !1,
			visible: !1
		}), t = Kr(e);
		return e.visible = this._hasVisibleEffects(), qr(), t;
	}
	_endCanvasTextureFrame(e) {
		Jr(e), this._syncCanvasTextureOwner(), Yr();
	}
	_syncCanvasTextureOwner() {
		Sr.has(this._canvasTextureOwner) && (this._canvasTextureOwner.visible = this._hasVisibleEffects(), Or());
	}
	_releaseCanvasTextureOwner() {
		let e = this._canvasTextureOwner;
		e && (e.closed = !0, Sr.delete(e), this._canvasTextureOwner = null, jr(), Or());
	}
	_getNativeTrailBloomSurface() {
		if (this.nativeTrailBloomSurface === void 0) {
			let e = y(), t = e.getContext("2d");
			this.nativeTrailBloomSurface = t ? {
				canvas: e,
				context: t,
				dpr: this.dpr
			} : null;
		}
		return this.nativeTrailBloomSurface && (this.nativeTrailBloomSurface.dpr = this.dpr), this.nativeTrailBloomSurface;
	}
	_renderLightBackgroundContrast(e, t = !1) {
		let n = this.contrastContext;
		if (n && this.contrastCanvas && (n.setTransform(this.dpr, 0, 0, this.dpr, 0, 0), n.clearRect(0, 0, this.width, this.height), !(this.config.outputCompositing === "browser-overlay" || this.config.lightBackgroundContrastAlpha <= 0))) {
			if (t) n.save(), n.setTransform(1, 0, 0, 1, 0, 0), n.globalCompositeOperation = "source-over", n.drawImage(this.canvas, 0, 0), n.restore();
			else {
				n.save(), n.globalCompositeOperation = "lighter";
				for (let t of this.trailStrokes) Y(t).length >= 2 && Ba(n, Y(t), e, this._getEffectiveOpacity(), this.fxConfig, !1, !1, null, t.trailFrameData);
				for (let t of this.waves) t.drawBase(n, e, this._getEffectiveOpacity(), !1, this.config.outputCompositing, this.dpr);
				for (let t of this.shards) t.draw(n, e, this._getEffectiveOpacity(), this.fxConfig);
				for (let t of this.waves) t.drawRings(n, e, this._getEffectiveOpacity(), !1, !1, null, this.dpr, this.config.outputCompositing);
				n.restore();
			}
			n.save(), n.setTransform(1, 0, 0, 1, 0, 0), n.globalCompositeOperation = "source-in", n.fillStyle = sr(Ic, this.config.lightBackgroundContrastAlpha), n.fillRect(0, 0, this.contrastCanvas.width, this.contrastCanvas.height), n.restore();
		}
	}
	_getSoftwareBloomRegions(e) {
		let t = this.fxConfig.bloom, n = 2 ** t.diffusion * e + 8, r = [], i = (e, t, i, a, o, s = [], c = []) => {
			mt(r, {
				x: e - n,
				y: t - n,
				width: i - e + n * 2,
				height: a - t + n * 2,
				emissionBounds: {
					x: e,
					y: t,
					width: i - e,
					height: a - t
				},
				waves: o ? [o] : [],
				trailBatches: s,
				shards: c
			});
		};
		for (let t of this.waves) {
			if (t.fx.bloom.clickEmissionScale <= 0) continue;
			let n = t.ageMs / this.fxConfig.disk.lifetimeMs, r = t.ageMs / this.fxConfig.rings.lifetimeMs, a = n < 1 ? this.fxConfig.disk.radius * H(this.fxConfig.disk.sizeKeys, n) * e : 0;
			if (r < 1) for (let n of t.rings) {
				let t = Mi(n, r, e, this.fxConfig.rings);
				a = Math.max(a, t.radius + t.width * .5);
			}
			a <= 0 || i(t.x - a, t.y - a, t.x + a, t.y + a, t, []);
		}
		let a = Math.max(1, this.fxConfig.trail.geometryWidth * e * t.trailCoverageScale * .5);
		for (let e of this.trailStrokes) {
			if (Y(e).length < 2) continue;
			let n = this._getTrailFrameData(e, t.trailEmission), r = this._getEffectiveOpacity() * (this.fxConfig.trail.trailOpacity ?? 1) * t.trailEmissionAlpha / Math.max(1, t.emissionRange) * 255, o = [], s = null;
			for (let t = 1; t < Y(e).length; t++) {
				if (n.segmentMaximumEnergies[t - 1] * r < .5) {
					s && (o.push(s), s = null);
					continue;
				}
				let i = Y(e)[t - 1], a = Y(e)[t];
				if (!s) {
					s = {
						firstSegment: t,
						lastSegment: t,
						minimumX: Math.min(i.x, a.x),
						minimumY: Math.min(i.y, a.y),
						maximumX: Math.max(i.x, a.x),
						maximumY: Math.max(i.y, a.y)
					};
					continue;
				}
				s.lastSegment = t, s.minimumX = Math.min(s.minimumX, i.x, a.x), s.minimumY = Math.min(s.minimumY, i.y, a.y), s.maximumX = Math.max(s.maximumX, i.x, a.x), s.maximumY = Math.max(s.maximumY, i.y, a.y);
			}
			if (s && o.push(s), o.length > 0) {
				let t = Math.min(...o.map((e) => e.minimumX)), n = Math.min(...o.map((e) => e.minimumY)), r = Math.max(...o.map((e) => e.maximumX)), s = Math.max(...o.map((e) => e.maximumY));
				i(t - a, n - a, r + a, s + a, null, o.map((t) => ({
					stroke: e,
					firstSegment: t.firstSegment,
					lastSegment: t.lastSegment
				})));
			}
		}
		for (let t of this.shards) {
			let n = this.fxConfig.shards, r = p(t.ageMs / t.lifetimeMs), a = t.size * H(n.sizeKeys, r) * e;
			a <= 0 || i(t.x - a, t.y - a, t.x + a, t.y + a, null, [], [t]);
		}
		return r.length === 0 ? [] : [{
			x: 0,
			y: 0,
			width: this.width,
			height: this.height,
			emissionBounds: ht(r.map((e) => e.emissionBounds)),
			waves: r.flatMap((e) => e.waves),
			trailBatches: r.flatMap((e) => e.trailBatches),
			shards: r.flatMap((e) => e.shards)
		}];
	}
	_getCanvasOverlayBounds(e) {
		let t = [], n = (e, n, r, i) => {
			!Number.isFinite(e) || !Number.isFinite(n) || !Number.isFinite(r) || !Number.isFinite(i) || r < e || i < n || t.push({
				x: e,
				y: n,
				width: r - e,
				height: i - n
			});
		}, r = this.fxConfig.bloom;
		for (let t of this.waves) {
			let i = 0, a = t.ageMs / t.fx.hit.lifetimeMs, o = t.ageMs / t.fx.flare.lifetimeMs, s = t.ageMs / t.fx.disk.lifetimeMs, c = t.ageMs / t.fx.rings.lifetimeMs;
			if (t.fx.hit.enabled && a < 1 && (i = Math.max(i, t.fx.hit.radius * e)), t.fx.flare.enabled && o < 1 && (i = Math.max(i, t.fx.flare.radius * e)), s < 1) {
				let n = t.fx.disk.radius * H(t.fx.disk.sizeKeys, s) * e, a = r.diskAlpha > 0 ? r.diskBlur * e * 3 : 0;
				i = Math.max(i, n + a);
			}
			if (c < 1) {
				let n = r.ringAlpha > 0 ? r.ringBlur * e * 3 : 0;
				for (let r of t.rings) {
					let a = Mi(r, c, e, t.fx.rings);
					i = Math.max(i, a.radius + a.width * .5 + n);
				}
			}
			i > 0 && n(t.x - i, t.y - i, t.x + i, t.y + i);
		}
		for (let t of this.shards) {
			let r = p(t.ageMs / t.lifetimeMs), i = t.size * H(this.fxConfig.shards.sizeKeys, r) * e;
			i > 0 && n(t.x - i, t.y - i, t.x + i, t.y + i);
		}
		let i = this.fxConfig.trail, a = Math.max(i.width * e * .5, i.outerGlowWidth * e * 3 + 2);
		for (let e of this.trailStrokes) {
			if (Y(e).length < 2) continue;
			let t = Infinity, r = Infinity, i = -Infinity, o = -Infinity;
			for (let n of Y(e)) t = Math.min(t, n.x), r = Math.min(r, n.y), i = Math.max(i, n.x), o = Math.max(o, n.y);
			n(t - a, r - a, i + a, o + a);
		}
		return ht(t);
	}
	_getCanvasOverlayPixelBounds(e) {
		let t = this._canvasBoundsScope;
		if (t?.valid && t.scale === e && t.dpr === this.dpr && t.width === this.canvas.width && t.height === this.canvas.height) {
			if (!t.ready) {
				let n = this._computeCanvasOverlayPixelBounds(e);
				return t.valid && (t.value = n, t.ready = !0), n;
			}
			return t.value;
		}
		return this._computeCanvasOverlayPixelBounds(e);
	}
	_invalidateCanvasBoundsScope() {
		this._canvasBoundsScope && (this._canvasBoundsScope.valid = !1);
	}
	_computeCanvasOverlayPixelBounds(e) {
		let t = this._getCanvasOverlayBounds(e);
		if (!t) return null;
		let n = Math.max(0, Math.floor(t.x * this.dpr)), r = Math.max(0, Math.floor(t.y * this.dpr)), i = Math.min(this.canvas.width, Math.ceil((t.x + t.width) * this.dpr)), a = Math.min(this.canvas.height, Math.ceil((t.y + t.height) * this.dpr));
		return {
			minimumX: n,
			minimumY: r,
			maximumX: i,
			maximumY: a,
			width: Math.max(0, i - n),
			height: Math.max(0, a - r)
		};
	}
	_captureCanvasOverlayAlpha(e) {
		if (this._getOverlayAlphaPolicy() !== "visual-max" || typeof this.context?.getImageData != "function") return null;
		let t = this._getCanvasOverlayPixelBounds(e);
		if (!t || t.width <= 0 || t.height <= 0) return null;
		try {
			return {
				...t,
				data: this.context.getImageData(t.minimumX, t.minimumY, t.width, t.height).data
			};
		} catch {
			return null;
		}
	}
	_prepareCanvasBloomTransportContext() {
		if (this._getOverlayAlphaPolicy() !== "visual-max") return null;
		if (!this.canvasBloomTransportCanvas) {
			let e = y(), t = e?.getContext?.("2d", {
				alpha: !0,
				willReadFrequently: !0
			});
			if (!e || !t) return null;
			this.canvasBloomTransportCanvas = e, this.canvasBloomTransportContext = t;
		}
		let e = this.canvasBloomTransportCanvas, t = this.canvasBloomTransportContext;
		return (e.width !== this.canvas.width || e.height !== this.canvas.height) && (e.width = this.canvas.width, e.height = this.canvas.height), t.setTransform(1, 0, 0, 1, 0, 0), t.clearRect(0, 0, e.width, e.height), t.setTransform(this.dpr, 0, 0, this.dpr, 0, 0), t.globalCompositeOperation = "lighter", t;
	}
	_limitCanvasOverlayAlpha(e, t = null, n = null, r = "lighter", i = !0) {
		let a = this._getOverlayAlphaPolicy(), o = this._getOverlayColorCompensation(), s = this._getEffectiveOverlayAlphaLimit(), c = o === "bright-core", l = a === "visual-max" || s < 1;
		if (!this._usesUnknownBrowserOverlay() || this._usesIndependentHostPayload() || !l && !c || this.webgpuEffectVisible || this.webglEffectVisible || this.webglBloomVisible || this.canvasSceneVisible || this.ownsCanvas && this.canvas.style.visibility === "hidden") return !0;
		let u = this._getCanvasOverlayPixelBounds(e);
		if (!u || u.width <= 0 || u.height <= 0) return !0;
		try {
			let e = this.context.getImageData(u.minimumX, u.minimumY, u.width, u.height);
			if (a === "visual-max") oe(e, t && t.minimumX === u.minimumX && t.minimumY === u.minimumY && t.width === u.width && t.height === u.height ? t.data : null, n ? n.getImageData(u.minimumX, u.minimumY, u.width, u.height).data : null, s, a, r);
			else if (s < 1) {
				let t = Math.round(p(s) * 255);
				for (let n = 3; n < e.data.length; n += 4) e.data[n] = Math.min(e.data[n], t);
			}
			return i && ae(e, o, this._getEffectiveOpacity()), this.context.putImageData(e, u.minimumX, u.minimumY), !0;
		} catch {}
		return a === "visual-max" || er(this.context, {
			minimumX: u.minimumX,
			minimumY: u.minimumY,
			maximumX: u.maximumX - 1,
			maximumY: u.maximumY - 1
		}, s), !1;
	}
	_getSoftwareBloomFrameSignature(e) {
		this._softwareBloomConfigSignature?.version !== this._fxConfigVersion && (this._softwareBloomConfigSignature = {
			version: this._fxConfigVersion,
			value: JSON.stringify(this.fxConfig)
		});
		let t = this.trailStrokes.map((e) => {
			let t = Y(e)[0], n = Y(e).at(-1);
			return [
				Y(e).length,
				t?.x,
				t?.y,
				t?.bornAt,
				n?.x,
				n?.y,
				n?.bornAt
			].join(",");
		}).join("|"), n = this.waves.map((e) => [
			e.x,
			e.y,
			e.ageMs,
			e.diskRotation,
			...e.rings.flatMap((e) => [
				e.radius,
				e.rotation,
				e.angularVelocity
			])
		].join(",")).join("|"), r = this.shards.map((e) => [
			e.kind,
			e.x,
			e.y,
			e.ageMs,
			e.rotation,
			e.size,
			e.textureFrame
		].join(",")).join("|"), i = this.fxConfig.bloom, a = this.fxConfig.trail;
		return [
			this.width,
			this.height,
			this.dpr,
			e,
			this.clickTimeMs,
			this.trailTimeMs,
			this._getEffectiveOpacity(),
			this.config.outputCompositing,
			this._getOverlayColorCompensation(),
			this._getEffectiveOverlayAlphaLimit(),
			this._getEffectiveHostCompositing(),
			this.compositingReferenceSource === null ? "unknown" : "known",
			this.config.themeColorMode,
			this.config.themeColor,
			this._themeHueShift,
			i.threshold,
			i.softKnee,
			i.intensity,
			i.diffusion,
			i.resolutionScale,
			i.trailEmission,
			i.trailEmissionAlpha,
			a.width,
			a.geometryWidth,
			this._softwareBloomConfigSignature.value,
			t,
			n,
			r
		].join(":");
	}
	_releaseSoftwareBloomFrame() {
		let e = this.lastSoftwareBloomFrame?.canvas;
		this.lastSoftwareBloomFrame = null, e && e !== this.canvas && (e.width = 0, e.height = 0);
	}
	_cacheSoftwareBloomFrame(e) {
		if (this.config.outputCompositing !== "browser-overlay" || this.canvas.width <= 0 || this.canvas.height <= 0) return;
		let t = this.lastSoftwareBloomFrame?.canvas, n = t && t !== this.canvas ? t : y(), r = n.getContext?.("2d", { alpha: !0 });
		if (!r) {
			this._releaseSoftwareBloomFrame();
			return;
		}
		try {
			(n.width !== this.canvas.width || n.height !== this.canvas.height) && (n.width = this.canvas.width, n.height = this.canvas.height), r.setTransform(1, 0, 0, 1, 0, 0), r.clearRect(0, 0, n.width, n.height), r.drawImage(this.canvas, 0, 0, this.canvas.width, this.canvas.height, 0, 0, n.width, n.height);
		} catch {
			this._releaseSoftwareBloomFrame();
			return;
		}
		this.lastSoftwareBloomFrame = {
			canvas: n,
			height: n.height,
			signature: this._getSoftwareBloomFrameSignature(e),
			width: n.width
		};
	}
	_drawCachedSoftwareBloomFrame(e) {
		let t = this.lastSoftwareBloomFrame;
		if (!t?.canvas || t.signature !== this._getSoftwareBloomFrameSignature(e)) return !1;
		try {
			return this.context.save(), this.context.setTransform(1, 0, 0, 1, 0, 0), this.context.globalAlpha = 1, this.context.globalCompositeOperation = "copy", this.context.drawImage(t.canvas, 0, 0, t.width, t.height, 0, 0, this.canvas.width, this.canvas.height), this.context.restore(), !0;
		} catch {
			return this.context.restore(), !1;
		}
	}
	_hasCachedSoftwareBloomFrame(e) {
		return this.config.outputCompositing === "browser-overlay" && this.lastSoftwareBloomFrame?.canvas !== void 0 && this.lastSoftwareBloomFrame.signature === this._getSoftwareBloomFrameSignature(e);
	}
	_renderSoftwareBloom(e) {
		this._cancelSoftwareBloomRelease();
		let t = this.fxConfig.bloom, n = t.diffusion, r = this._getSoftwareBloomRegions(e), i = ht(r), a = this._captureCanvasOverlayAlpha(e), o = this._prepareCanvasBloomTransportContext(), s = {
			encodingRange: t.emissionRange,
			threshold: t.threshold,
			softKnee: t.softKnee,
			clamp: t.clamp,
			intensity: t.intensity,
			diffusion: n,
			opacity: this._getEffectiveOpacity(),
			outputCompositing: this.config.outputCompositing,
			overlayColorCompensation: "none",
			overlayAlphaPolicy: this._getOverlayAlphaPolicy(),
			overlayAlphaLimit: this._getEffectiveOverlayAlphaLimit(),
			hostCompositing: this._getEffectiveHostCompositing(),
			enforceOverlayAlphaLimit: this._usesUnknownBrowserOverlay()
		}, c = 0, l = !1;
		for (let i = 0; i < r.length; i++) {
			let a = r[i], u = this._getBloomRenderer(i), d = u.beginFrame(this.width, this.height, t.resolutionScale, a, n, this.dpr, a.emissionBounds);
			if (!d) {
				u.available || (this.bloomRenderer.available = !1, l = !0);
				continue;
			}
			let f = u.beginCoverageFrame(this.config.outputCompositing);
			c += u.sourceWidth * u.sourceHeight, d.save();
			for (let t of a.trailBatches) {
				let n = t.stroke;
				Y(n).length >= 2 && Ha(d, Y(n), e, this._getEffectiveOpacity(), this.fxConfig, n.trailFrameData, t.firstSegment, t.lastSegment);
			}
			for (let t of a.waves) t.drawBloom(d, e, this._getEffectiveOpacity());
			for (let t of a.shards) t.drawBloom(d, e, this._getEffectiveOpacity(), this.fxConfig);
			if (d.restore(), f) {
				f.save();
				for (let t of a.trailBatches) {
					let n = t.stroke;
					Y(n).length >= 2 && Va(f, Y(n), e, this._getEffectiveOpacity(), this.fxConfig, n.trailFrameData, t.firstSegment, t.lastSegment);
				}
				for (let t of a.waves) t.drawBloomCoverage(f, e, this._getEffectiveOpacity());
				for (let t of a.shards) t.drawBloomCoverage(f, e, this._getEffectiveOpacity(), this.fxConfig);
				f.restore();
			}
			let p = !1;
			this.context.save();
			try {
				this.config.outputCompositing === "browser-overlay" && (this.context.globalCompositeOperation = "lighter"), p = u.composite(this.context, s), p && o && u.drawCurrentOutput(o);
			} finally {
				this.context.restore();
			}
			p || (this.bloomRenderer.available = !1, l = !0);
		}
		if (!l) {
			let t = this._canvasBoundsScope;
			this._limitCanvasOverlayAlpha(e, a, o, "lighter", !1) && t?.valid && t === this._canvasBoundsScope && this._getOverlayColorCompensation() === "none" && (t.softwareAlphaComplete = !0), this._cacheSoftwareBloomFrame(e);
		}
		if (this.softwareBloomFrameStats = {
			regionCount: r.length,
			processedSourcePixels: c,
			combinedBoundsPixels: i ? Math.max(1, Math.round(i.width * this.dpr)) * Math.max(1, Math.round(i.height * this.dpr)) : 0
		}, this._trimBloomRendererPool(r.length), l) {
			let t = this._hasCachedSoftwareBloomFrame(e);
			this._drawCanvasFallbackFrame(e, !0, !1), t && (this._drawCanvasFallbackFrame(e, !1, !1), this._drawCachedSoftwareBloomFrame(e) || this._drawCanvasFallbackFrame(e, !0, !1)), this._renderLightBackgroundContrast(e, !1), this._setResolvedBloomBackend("native");
		}
	}
	_renderWebGL2Scene(e, t) {
		let n = this.fxConfig.bloom;
		if (!e?.available || e.contextLost) return !1;
		if (!this.trailStrokes.some((e) => Y(e).length >= 2) && this.waves.length === 0 && this.shards.length === 0) return e.clear(), !0;
		try {
			e.beginFrame();
			for (let n of this.trailStrokes) Y(n).length < 2 || Ja(e, Y(n), t, this._getEffectiveOpacity(), this.fxConfig, n.trailFrameData);
			for (let n of this.waves) n.appendWebGLSceneDiskLayer(e, t, this._getEffectiveOpacity());
			for (let n of this.waves) n.appendWebGLSceneAdditiveLayer(e, t, this._getEffectiveOpacity());
			for (let n of this.shards) n.appendWebGLScene(e, t, this._getEffectiveOpacity(), this.fxConfig);
			if (!e.renderScene({
				outputCompositing: this.config.outputCompositing,
				hostCompositing: this._getEffectiveHostCompositing(),
				bloomEnabled: D(n.intensity) > 0,
				diskEmissionScale: n.clickEmissionScale * n.diskEmissionAlpha,
				ringEmissionScale: n.clickEmissionScale * n.ringEmissionAlpha
			})) return !1;
			e.beginFrame({ preserveSceneStats: !0 });
			let r = e.render({
				threshold: n.threshold,
				softKnee: n.softKnee,
				clamp: n.clamp,
				intensity: n.intensity,
				diffusion: n.diffusion,
				opacity: this._getEffectiveOpacity(),
				outputCompositing: this.config.outputCompositing,
				overlayColorCompensation: this._getOverlayColorCompensation(),
				overlayAlphaPolicy: this._getOverlayAlphaPolicy(),
				overlayAlphaLimit: this._getEffectiveOverlayAlphaLimit(),
				hostCompositing: this._getEffectiveHostCompositing(),
				webgpuHdrPeak: this.config.webgpuHdrPeak,
				webgpuHdrBrightness: this.config.webgpuHdrBrightness,
				webgpuHdrColorPreservation: this.config.webgpuHdrColorPreservation,
				webgpuHdrWhiteCore: this.config.webgpuHdrWhiteCore,
				webgpuHdrWhiteStart: this.config.webgpuHdrWhiteStart,
				webgpuHdrWhiteEnd: this.config.webgpuHdrWhiteEnd
			}, { preserveCanvas: !0 });
			return this.webglBloomFrameStats = {
				available: e.available,
				...e.stats
			}, r;
		} catch (t) {
			return console.warn("[BAClickFX] WebGL2 Scene 渲染失败:", t), e.clear(), !1;
		}
	}
	_renderWebGL2ClickEffects(e) {
		return this._renderWebGL2Scene(this.webglEffectRenderer, e);
	}
	_renderGPUClickEffects(e, t) {
		return e === "webgl2" ? this._renderWebGL2ClickEffects(t) : this._renderWebGL2Scene(this.webgpuEffectRenderer, t);
	}
	_clearLightBackgroundContrast() {
		this.contrastContext && (this.contrastContext.setTransform(this.dpr, 0, 0, this.dpr, 0, 0), this.contrastContext.clearRect(0, 0, this.width, this.height));
	}
	_renderCanvasSceneEffects(e, t) {
		let n = this.canvasSceneRenderer;
		if (!n?.available || n.contextLost) return !1;
		try {
			n.beginFrame(), this.context.globalCompositeOperation = "lighter", this._drawCanvasTrails(e, t, !0);
			for (let t of this.waves) t.drawDiskLayer(this.context, e, this._getEffectiveOpacity(), !1, this.dpr), t.appendCanvasSceneCoverage(n, e, this._getEffectiveOpacity());
			for (let t of this.waves) t.drawAdditiveBase(this.context, e, this._getEffectiveOpacity(), !0);
			this._drawWaveRings(e, t, !0, "scene", "coverage", 1);
			for (let t of this.shards) t.draw(this.context, e, this._getEffectiveOpacity(), this.fxConfig);
			if (t) {
				if (!this.nativeClickBloomSurface) {
					let e = y(), t = e.getContext("2d");
					if (!t) return !1;
					this.nativeClickBloomSurface = {
						canvas: e,
						context: t
					};
				}
				let { canvas: t, context: n } = this.nativeClickBloomSurface, r = Math.max(1, Math.ceil(this.canvas.width * .5)), i = Math.max(1, Math.ceil(this.canvas.height * .5));
				(t.width !== r || t.height !== i) && (t.width = r, t.height = i), n.setTransform(1, 0, 0, 1, 0, 0), n.clearRect(0, 0, r, i), n.setTransform(r / this.width, 0, 0, i / this.height, 0, 0), this._drawNativeClickBloom(e, n, "host-additive");
			}
			return n.render(this.canvas, t ? this.nativeClickBloomSurface.canvas : null);
		} catch (e) {
			return console.warn("[BAClickFX] Canvas Scene Final Pass 渲染失败:", e), n.clear(), !1;
		}
	}
	_drawCanvasFallbackPass(e, t) {
		this.context.setTransform(this.dpr, 0, 0, this.dpr, 0, 0), this.context.clearRect(0, 0, this.width, this.height), this.context.globalCompositeOperation = this._getCanvasOutputCompositing() === "browser-overlay" ? "source-over" : "lighter", this._drawCanvasTrails(e, t), this._drawCanvasClickEffects(e, t);
	}
	_drawCanvasFallbackFrame(e, t) {
		this._invalidateCanvasBoundsScope(), this.canvasNativeSceneAlphaSnapshot = null, t && this._usesUnknownBrowserOverlay() && !this._usesIndependentHostPayload() && this._getOverlayAlphaPolicy() === "visual-max" && (this._drawCanvasFallbackPass(e, !1), this.canvasNativeSceneAlphaSnapshot = this._captureCanvasOverlayAlpha(e)), this._drawCanvasFallbackPass(e, t);
	}
	_finalizeCanvasOverlayAlpha(e) {
		let t = this.canvasNativeSceneAlphaSnapshot;
		this.canvasNativeSceneAlphaSnapshot = null;
		let n = this._canvasBoundsScope;
		n?.valid && n.softwareAlphaComplete && n.scale === e && n.dpr === this.dpr && n.width === this.canvas.width && n.height === this.canvas.height || this._limitCanvasOverlayAlpha(e, t, null, t ? "source-over" : "lighter");
	}
	_restoreCanvasOutputAfterContextLoss(a) {
		this._invalidateCanvasBoundsScope();
		let o = this._getScale(), s = e, c = t, l = n, u = r, d = a;
		this._setResolvedBloomBackend(d), this.resolvedBloomBackend === "native" && (d = "native");
		let f = !1, p = this._beginCanvasTextureFrame();
		try {
			this.context.save(), f = !0, i(this._themeHueShift, this._relativeOklchTheme, this._gradientEnergyCache, /* @__PURE__ */ new WeakMap()), this._drawCanvasFallbackFrame(o, d === "native"), this._renderLightBackgroundContrast(o, d === "software"), d === "software" && this._hasVisibleEffects() && (this._renderSoftwareBloom(o), this.bloomRenderer.available || (d = "native"));
		} catch (e) {
			console.warn("[BAClickFX] WebGL Context 丢失回退失败:", e), d = "native";
			try {
				this._drawCanvasFallbackFrame(o, !0), this._renderLightBackgroundContrast(o, !1);
			} catch (e) {
				console.warn("[BAClickFX] 原生 Canvas 回退失败:", e);
			}
		} finally {
			i(s, c, l, u);
			try {
				f && this.context.restore();
			} finally {
				this._endCanvasTextureFrame(p);
			}
		}
		this._finalizeCanvasOverlayAlpha(o), this._setResolvedBloomBackend(d), this._setCanvasOutputVisible(!0), this._flushCompositingMountRefresh();
	}
	_drawCanvasClickEffects(e, t) {
		let n = this._getCanvasOutputCompositing(), r = "none", i = this._getEffectiveOverlayAlphaLimit();
		for (let a of this.waves) a.drawBase(this.context, e, this._getEffectiveOpacity(), t, n, this.dpr, r, i);
		this._drawWaveRings(e, t, !1, n, r, i);
		for (let t of this.shards) t.draw(this.context, e, this._getEffectiveOpacity(), this.fxConfig, n, r, i);
		t && this._drawNativeClickBloom(e);
	}
	_drawNativeClickBloom(e, t = this.context, n = this._getCanvasOutputCompositing()) {
		let r = this.fxConfig.bloom, i = this._getEffectiveOpacity();
		if (r.intensity <= 0 || r.clickEmissionScale <= 0 || i <= 0) return;
		let a = r.clickEmissionScale, o = [
			0,
			0,
			0
		];
		t.save(), t.globalCompositeOperation = "lighter", t.globalAlpha = i, t.shadowBlur = 0;
		for (let s of this.waves) {
			let c = [], l = this.fxConfig.disk, u = s.ageMs / l.lifetimeMs;
			if (u < 1 && r.diskAlpha > 0 && r.diskBlur > 0) {
				let t = l.radius * H(l.sizeKeys, u) * e, n = J(l.colorKeys, u, r.diskEmission * a * r.diskEmissionAlpha), i = Qr(r);
				i.blurScale = r.diskBlur / 65;
				let s = _i(), d = (2 * t / 16) ** 2 * r.diskAlpha / .65;
				for (let e = 0; e < s.length; e += 4) o[0] = n[0] * s[e], o[1] = n[1] * s[e + 1], o[2] = n[2] * s[e + 2], $r(i, o, d, s[e + 3] * t ** 2);
				c.push(i);
			}
			let d = this.fxConfig.rings, f = s.ageMs / d.lifetimeMs;
			if (f < 1 && r.ringAlpha > 0 && r.ringBlur > 0) {
				let t = J(d.colorKeys, f, d.hdrIntensity * a * r.ringEmissionAlpha);
				for (let n of s.rings) {
					let i = Mi(n, f, e, d), a = Qr(r);
					a.blurScale = r.ringBlur / 80, a.radius = i.radius, a.width = i.width;
					let s = ki(d), l = Math.min(1, Math.max(1e-6, i.width * this.dpr * r.resolutionScale * .75)), u = B * i.radius * i.width / 64 * r.ringAlpha / .35 / l;
					for (let e = 0; e < 64; e++) {
						let n = 0;
						for (let t = 0; t < s; t++) n += yi((e + .5) / 64, (t + .5) / s, i.threshold, d);
						n *= l / s, o[0] = t[0] * n, o[1] = t[1] * n, o[2] = t[2] * n, $r(a, o, u, i.radius * i.radius);
					}
					c.push(a);
				}
			}
			let p = s.x, m = s.y, h = ti(c, this.width, this.height, this.dpr, r);
			if (!h) continue;
			let g = t.createRadialGradient(p, m, 0, p, m, h.radius);
			for (let e of h.stops) {
				let t = n === "scene" ? lr(e.energy, 1) : n === "browser-overlay" ? hr(e.energy, 1, A(e.transport * 1), "none", this._getEffectiveOverlayAlphaLimit(), i) : dr(e.energy, 1, A(e.transport * 1));
				g.addColorStop(e.position, t);
			}
			t.fillStyle = g, t.fillRect(p - h.radius, m - h.radius, h.radius * 2, h.radius * 2);
		}
		t.restore();
	}
	_drawCanvasTrails(e, t, n = !1) {
		let r = t ? this._getNativeTrailBloomSurface() : null, i = n ? "scene" : this._getCanvasOutputCompositing(), a = this._getEffectiveOverlayAlphaLimit();
		for (let o = this.trailStrokes.length - 1; o >= 0; o--) {
			let s = this.trailStrokes[o];
			Y(s).length < 2 || (this._getTrailFrameData(s, this.fxConfig.bloom.trailEmission), Ba(this.context, Y(s), e, this._getEffectiveOpacity(), this.fxConfig, t, r, s.trailFrameData, n, i, "none", a));
		}
	}
	_renderWebGL2Bloom(e) {
		let t = this.webglBloomRenderer;
		if (!t || !this._resizeWebGLBloomRenderer()) {
			this._fallbackFromWebGL2(e);
			return;
		}
		if (!this._renderWebGL2Scene(t, e)) {
			this._fallbackFromWebGL2(e);
			return;
		}
		this._setWebGLBloomVisible(!0), this._setCanvasOutputVisible(!1);
	}
	_fallbackFromWebGL2(e) {
		this._setWebGLBloomVisible(!1);
		let t = this._resolveCanvasFallbackBloomBackend();
		if (this._setResolvedBloomBackend(t), t = this._resolveCanvasFallbackBloomBackend(), t === "software") {
			this._drawCanvasFallbackFrame(e, !1, !1), this._renderLightBackgroundContrast(e, !0), this._setResolvedBloomBackend("software"), this._renderSoftwareBloom(e);
			return;
		}
		this._drawCanvasFallbackFrame(e, !0, !1), this._renderLightBackgroundContrast(e, !1), this._setResolvedBloomBackend("native");
	}
	_drawWaveRings(e, t, n = !1, r = this._getCanvasOutputCompositing(), i = "none", a = this._getEffectiveOverlayAlphaLimit()) {
		for (let o of this.waves) o.drawRings(this.context, e, this._getEffectiveOpacity(), t, this.dpr, r, n, i, a);
	}
	_hasCompositingReference() {
		return this.compositingReferenceSource !== null;
	}
	_applyCompositingReferenceToRenderers(e, t, n, r, i) {
		let a = [
			{
				name: "WebGPU",
				renderer: this.webgpuEffectRenderer,
				discard: () => {
					this._setWebGPUEffectVisible(!1), this._destroyWebGPUEffectRenderer();
				}
			},
			{
				name: "纯 WebGL2",
				renderer: this.webglEffectRenderer,
				discard: () => {
					this._setWebGLEffectVisible(!1), this._destroyWebGLEffectRenderer();
				}
			},
			{
				name: "WebGL2 Bloom",
				renderer: this.webglBloomRenderer,
				discard: () => {
					this._setWebGLBloomVisible(!1), this._destroyWebGLBloomRenderer();
				}
			},
			{
				name: "Canvas Final Pass",
				renderer: this.canvasSceneRenderer,
				discard: () => {
					this._setCanvasSceneVisible(!1), this._destroyCanvasSceneRenderer();
				}
			}
		].filter((e) => e.renderer), o = [], s = null;
		for (let n of a) {
			let r = !1;
			try {
				r = n.renderer.setCompositingReference(e, { fit: t });
			} catch (e) {
				console.warn(`[BAClickFX] ${n.name} 背景更新失败:`, e);
			}
			if (!r) {
				s = n;
				break;
			}
			o.push(n);
		}
		if (!s) return !0;
		let c = !1;
		for (let e = o.length - 1; e >= 0; e--) {
			let t = o[e], i = !1;
			try {
				i = t.renderer.setCompositingReference(n, { fit: r });
			} catch (e) {
				console.warn(`[BAClickFX] ${t.name} 背景回滚失败:`, e);
			}
			i || (t.discard(), c = !0);
		}
		return c && (i && this._invalidateSceneBackgroundOutputs(), this._requestRender()), !1;
	}
	_getResolvedWebGPUOutputMode() {
		let e = on(this.config.effectBackend);
		if (e !== "webgpu" && e !== "auto" || !this.ownsCanvas || !this.overlayParent) return "unavailable";
		let t = this.webgpuEffectRenderer;
		return t?.deviceManager.outputMode === "extended" ? "extended" : t?.deviceManager.outputMode === "standard" ? "standard" : t?.status === "pending" || t?.status === "ready" || !this.webgpuEffectUnavailable && (e === "webgpu" || e === "auto") ? "pending" : "unavailable";
	}
}, Rc = "baclickfxhostcompositingchange";
function zc(e) {
	return typeof requestAnimationFrame == "function" ? requestAnimationFrame(e) : setTimeout(() => e(performance.now()), 1e3 / 60);
}
function Bc() {
	return typeof window > "u" || typeof window.PointerEvent == "function" ? !1 : typeof window.TouchEvent == "function" || "ontouchstart" in window || Number(window.navigator?.maxTouchPoints) > 0;
}
function Vc(e) {
	if (!e) return null;
	let t, n;
	try {
		t = e.naturalWidth ?? e.videoWidth ?? e.displayWidth ?? e.width, n = e.naturalHeight ?? e.videoHeight ?? e.displayHeight ?? e.height;
	} catch {
		return null;
	}
	return !Number.isFinite(t) || !Number.isFinite(n) || t <= 0 || n <= 0 ? null : {
		width: t,
		height: n
	};
}
function Hc(e) {
	if (typeof e == "string") {
		let t = typeof document < "u" && typeof document.querySelector == "function" ? document.querySelector(e) : null;
		if (!t) throw Error("BAClickFX 找不到 target");
		return t;
	}
	return e ?? null;
}
function Uc(e) {
	let t = document.createElement("div");
	return t.setAttribute("aria-hidden", "true"), t.style.position = e ? "fixed" : "absolute", t.style.inset = "0", t.style.width = "100%", t.style.height = "100%", t.style.pointerEvents = "none", t.style.zIndex = "2147483647", t.style.isolation = "isolate", t;
}
var Wc = class extends Lc {
	constructor(e = {}) {
		super(), kn(e, { allowInstanceOptions: !0 });
		let t = typeof document < "u" && typeof window < "u";
		if (!t && typeof OffscreenCanvas > "u") throw Error("BAClickFX 需要浏览器 DOM 或 Web Worker (OffscreenCanvas) 环境");
		if (!t && !_(e.target)) throw Error("BAClickFX 在 Worker 中需要显式传入 OffscreenCanvas target");
		let { target: n, inputFilter: r, ...i } = e;
		if (this.config = An(i), this.inputFilter = typeof e.inputFilter == "function" ? e.inputFilter : null, this.host = Hc(e.target), this.ownsCanvas = !v(this.host), this.ownsCanvas || (this.config.isolatedCompositing = !1), this.canvas = v(this.host) ? this.host : y(), this.contrastCanvas = this.ownsCanvas ? y() : null, this.webglBloomCanvas = null, this.webglBloomRenderer = null, this.webglBloomUnavailable = !1, this.webglBloomVisible = !1, this.webglEffectCanvas = null, this.webglEffectRenderer = null, this.webglEffectUnavailable = !1, this.webglEffectVisible = !1, this.webgpuEffectCanvas = null, this.webgpuEffectRenderer = null, this.webgpuEffectUnavailable = !1, this.webgpuEffectVisible = !1, this.canvasSceneCanvas = null, this.canvasSceneRenderer = null, this.canvasSceneUnavailable = !1, this.canvasSceneVisible = !1, this.compositingReferenceSource = null, this.compositingReferenceFit = "cover", this.compositingMountPending = !1, this.hostCompositingState = this._resolveHostCompositingState(), !this.canvas) throw Error("BAClickFX 找不到 target");
		if (this.ownsCanvas) {
			let e = this.host ?? document.body;
			this.overlayMountParent = e, this.overlayRoot = Uc(!this.host), b(this.canvas, !1, "2147483646", ""), b(this.contrastCanvas, !1, "2147483647", "darken");
		} else this.overlayMountParent = null, this.overlayRoot = null, this.overlayParent = null;
		let a = _(this.canvas), o = !a || this.config.effectBackend === "canvas2d";
		try {
			if (this.context = o ? this.canvas.getContext("2d") : null, this.contrastContext = this.contrastCanvas?.getContext("2d") ?? null, !this.context && o) throw Error("BAClickFX 无法创建 Canvas 2D 上下文");
		} catch (e) {
			throw Error("BAClickFX 无法创建 Canvas 2D 上下文", { cause: e });
		}
		this._applyCompositingMount(), this.canvas.style && (this.canvas.style.touchAction = this.config.touchAction), this.bloomRenderer = new No(() => y()), this.bloomRenderers = this.bloomRenderer ? [this.bloomRenderer] : [], this.resolvedEffectBackend = this._getRequestedEffectBackendState(), this.resolvedBloomBackend = this._getRequestedBloomBackendState(), this.softwareBloomFrameStats = {
			regionCount: 0,
			processedSourcePixels: 0,
			combinedBoundsPixels: 0
		}, this.lastSoftwareBloomFrame = null, this.softwareBloomIdleTimer = null, this.gpuFrameIdleTimer = null, this.canvasBloomTransportCanvas = null, this.canvasBloomTransportContext = null, this.canvasNativeSceneAlphaSnapshot = null, this.webglBloomFrameStats = {
			available: !1,
			vertexCount: 0,
			levelCount: 0,
			bloomPixels: 0
		}, this.nativeTrailBloomSurface = void 0, this.nativeClickBloomSurface = null, this.width = 0, this.height = 0, this.dpr = 1, this.fxConfig = structuredClone(W), this._gradientEnergyCache = /* @__PURE__ */ new WeakMap(), this._fxConfigVersion = 0, this._softwareBloomConfigSignature = null, this._themeVersion = 0, this._themeHueShift = ir(this.config.themeColor), this._relativeOklchTheme = this.config.themeColorMode === "relative-oklch" ? Jn(this.config.themeColor) : null, this.waves = [], this.shards = [], this.trailStrokes = [], this.currentTrailStroke = null, this.activeTrailOwnerId = null, this.nextTrailOwnerId = 1, this.trailShardCounts = /* @__PURE__ */ new Map(), this.activePointerId = null, this.activePointerSource = null, this.fallbackTouchPointerId = null, this.lastPointerPosition = null, this.lastPointerTime = 0, this.lastInputSampleSourceTime = null, this.trailDistanceSinceShard = 0, this.touchGestureStarts = /* @__PURE__ */ new Map(), this.touchPointerFilterResults = [], this.closedShadowPointerDecisions = /* @__PURE__ */ new WeakMap(), this.usesTouchInputFallback = Bc(), this.touchActionListenersAttached = !1, this.closedShadowTouchListenersAttached = !1;
		let s = performance.now();
		if (this.clickTimeMs = 0, this.trailTimeMs = 0, this.lastClickTimeSource = s, this.lastTrailTimeSource = s, this.animationFrame = null, this.lastFrameTime = null, this.renderingFrame = !1, this.paused = !1, this.destroyed = !1, this.domPointerListenersAttached = !1, this._onResize = () => this._resize(), this._onPointerDown = this._handlePointerDown.bind(this), this._onPointerMove = this._handlePointerMove.bind(this), this._onPointerUp = this._handlePointerUp.bind(this), this._onPointerCancel = this._handlePointerCancel.bind(this), this._onClosedShadowPointerDown = this._handleClosedShadowPointerDown.bind(this), this._onTouchStart = this._handleTouchStart.bind(this), this._onTouchMove = this._handleTouchMove.bind(this), this._onTouchEnd = this._handleTouchEnd.bind(this), this._onBlur = this._cancelPointer.bind(this), this._onFrame = this._renderFrame.bind(this), this._onWebGLContextLost = this._handleWebGLContextLost.bind(this), this._onWebGLContextRestored = this._handleWebGLContextRestored.bind(this), this._onWebGLEffectContextLost = this._handleWebGLEffectContextLost.bind(this), this._onWebGLEffectContextRestored = this._handleWebGLEffectContextRestored.bind(this), this._onCanvasSceneContextLost = this._handleCanvasSceneContextLost.bind(this), this._onCanvasSceneContextRestored = this._handleCanvasSceneContextRestored.bind(this), this._resize(), a && !o && !this._prepareWebGLEffectBackend()) {
			if (this.context = this.canvas.getContext("2d"), !this.context) throw this.animationFrame !== null && (u(this.animationFrame), this.animationFrame = null), Error("BAClickFX 无法在 OffscreenCanvas 上初始化 WebGL2；请使用新的画布并显式选择 Canvas2D");
			this.context.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
		}
		this._directOffscreenContextType = a ? this.context ? "2d" : "webgl2" : null, typeof window < "u" && window.addEventListener("resize", this._onResize), this.config.inputSource === "dom" && typeof window < "u" && this._attachDomPointerListeners(), typeof window < "u" && window.addEventListener("blur", this._onBlur), this.host && !v(this.host) && typeof ResizeObserver < "u" ? (this.resizeObserver = new ResizeObserver(this._onResize), this.resizeObserver.observe(this.host)) : this.resizeObserver = null;
	}
	_getOverlayLayers() {
		return [
			this.canvas,
			this.webglBloomCanvas,
			this.webglEffectCanvas,
			this.webgpuEffectCanvas,
			this.canvasSceneCanvas,
			this.contrastCanvas
		].filter(Boolean);
	}
	_getEffectiveHostCompositing() {
		return this._resolveHostCompositingState().resolvedHostCompositing;
	}
	getEffectiveHostCompositing() {
		return this._getEffectiveHostCompositing();
	}
	_resolveHostCompositingState() {
		let e = bn({
			outputCompositing: this.config.outputCompositing,
			requestedHostCompositing: this.config.hostCompositing,
			hostCompositingSurface: this.config.hostCompositingSurface,
			hasCompositingReference: this._hasActiveCompositingReference()
		});
		return {
			requestedHostCompositing: this.config.hostCompositing,
			hostCompositingSurface: this.config.hostCompositingSurface,
			...e
		};
	}
	_syncHostCompositingState() {
		this._invalidateCanvasBoundsScope();
		let e = this.hostCompositingState, t = this._resolveHostCompositingState(), n = e && e.requestedHostCompositing === t.requestedHostCompositing && e.resolvedHostCompositing === t.resolvedHostCompositing && e.hostCompositingSurface === t.hostCompositingSurface && e.compositingWarning === t.compositingWarning;
		if (this.hostCompositingState = t, !(n || typeof CustomEvent != "function" || typeof this.canvas?.dispatchEvent != "function")) try {
			this.canvas.dispatchEvent(new CustomEvent(Rc, { detail: { ...t } }));
		} catch {}
	}
	_requestCompositingMountRefresh() {
		if (this._syncHostCompositingState(), this._hasVisibleEffects()) {
			this.compositingMountPending = !0;
			return;
		}
		this.compositingMountPending = !1, this._applyCompositingMount();
	}
	_flushCompositingMountRefresh() {
		this.compositingMountPending && (this.compositingMountPending = !1, this._applyCompositingMount());
	}
	_applyCompositingMount() {
		let e = this._usesIndependentHostPayload(), t = this.config.hostCompositingSurface === "dom-backdrop";
		if (!this.ownsCanvas || !this.overlayMountParent || !this.overlayRoot) return;
		let n = this.config.isolatedCompositing || e, r = n ? this.overlayRoot : this.overlayMountParent;
		this.overlayRoot.style.mixBlendMode = e && t ? this._getEffectiveHostCompositing() : "";
		for (let t of this._getOverlayLayers()) {
			let n = t === this.contrastCanvas && !e;
			t.style.mixBlendMode = n ? "darken" : "";
		}
		n && this.overlayMountParent.appendChild(this.overlayRoot);
		for (let e of this._getOverlayLayers()) e.style.position = n || this.host ? "absolute" : "fixed", r.appendChild(e);
		n || this.overlayRoot.remove(), this.overlayParent = r;
	}
	_getScale() {
		return this.config.scale * (this.height / W.referenceHeight) * 1;
	}
	_requestRender() {
		this._invalidateCanvasBoundsScope(), this._syncCanvasTextureOwner(), this._hasVisibleEffects() && this._cancelSoftwareBloomRelease(), this._hasVisibleEffects() && this._cancelGpuFrameRelease(), !(this.destroyed || this.paused || this.animationFrame !== null) && (this.lastFrameTime = this.lastFrameTime ?? performance.now(), this.animationFrame = zc(this._onFrame));
	}
	_renderFrame(e) {
		let t = this._trailRenderDepth > 0 ? this.trailStrokes.map((e) => ({
			stroke: e,
			data: e.trailFrameData,
			cache: e.trailFrameCache,
			work: e.trailWork
		})) : null;
		if (t) for (let { stroke: e } of t) e.trailFrameData = e.trailFrameCache = e.trailWork = null;
		this._trailRenderDepth = (this._trailRenderDepth ?? 0) + 1;
		try {
			return this._renderFrameBody(e);
		} finally {
			if (this._trailRenderDepth--, t) for (let e of t) {
				let { stroke: t, data: n, cache: r, work: i } = e;
				w(t.trailWork);
				let a = !this.destroyed && this.trailStrokes.includes(t) && Y(t).length >= 2;
				t.trailFrameData = a ? n : null, t.trailFrameCache = a ? r : null, t.trailWork = a ? i : null, a || w(i);
			}
		}
	}
	_renderFrameBody(a) {
		if (this._invalidateCanvasBoundsScope(), this.destroyed || this.paused) {
			this.animationFrame = null, this.lastFrameTime = null;
			return;
		}
		this.animationFrame = null, this._advanceClickTime(a), this._advanceTrailTime(a);
		let o = this._getScale(), s = this._prepareEffectBackend(), c = s !== null, l = c ? s : this._resolveBloomBackend();
		this._setResolvedBloomBackend(l), !c && this.resolvedBloomBackend !== l && (l = this._resolveBloomBackend());
		let u = l === "software", d = l === "webgl2", f = l === "native", p = this._prepareCanvasSceneBackend(c, l), m = !c && l === "native" && !p && this._hasCachedSoftwareBloomFrame(o);
		!u && !m && this._releaseSoftwareBloomFrame(), m && (f = !1);
		let h = !c && !p && !d, g = h && f && this._usesUnknownBrowserOverlay() && !this._usesIndependentHostPayload() && this._getOverlayAlphaPolicy() === "visual-max", _ = h && !g, v = !1;
		if (this.lastFrameTime = a, c || (this._setWebGLEffectVisible(!1), this._setWebGPUEffectVisible(!1)), !p) {
			let e = this.canvasSceneVisible;
			this._setCanvasSceneVisible(!1), e && this._setCanvasOutputVisible(!0);
		}
		this._setWebGLBloomVisible(!c && d), !this.context && !c && (this.context = this.canvas.getContext?.("2d") ?? null), this.context && (this.context.setTransform(this.dpr, 0, 0, this.dpr, 0, 0), this.context.clearRect(0, 0, this.width, this.height));
		let y = e, b = t, x = n, S = r, C = this._canvasBoundsScope, w = !1;
		this.canvasNativeSceneAlphaSnapshot = null;
		let T = this._beginCanvasTextureFrame();
		try {
			if (!c && this.context && (this.context.save(), w = !0), i(this._themeHueShift, this._relativeOklchTheme, this._gradientEnergyCache, /* @__PURE__ */ new WeakMap()), this.context && (this.context.globalCompositeOperation = this._getCanvasOutputCompositing() === "browser-overlay" ? "source-over" : "lighter"), this.renderingFrame = !0, this._updateTrail(this.trailTimeMs, o, f, _, c || d), this._updateWaves(this.clickTimeMs, o, f, _), _ && this._drawWaveRings(o, f), this._updateShards(this.clickTimeMs, this.trailTimeMs, o, _), _ && f && this._drawNativeClickBloom(o), c) {
				if (this._renderGPUClickEffects(s, o)) this._setWebGLEffectVisible(s === "webgl2"), this._setWebGPUEffectVisible(s === "webgpu"), this._setResolvedEffectBackend(s);
				else {
					let e = s;
					c = !1, s = null, this._setResolvedEffectBackend(e === "webgpu" ? "pending" : "canvas2d"), this._setWebGLEffectVisible(!1), this._setWebGPUEffectVisible(!1), l = this._resolveBloomBackend(), u = l === "software", d = l === "webgl2", f = l === "native", this._setResolvedBloomBackend(l), this.resolvedBloomBackend !== l && (l = this._resolveBloomBackend(), u = l === "software", d = l === "webgl2", f = l === "native"), this._setWebGLBloomVisible(d), this._drawCanvasFallbackFrame(o, f);
				}
			} else p ? (v = this._renderCanvasSceneEffects(o, f), v || (this._setCanvasSceneVisible(!1), this._drawCanvasFallbackFrame(o, f)), this._setCanvasSceneVisible(v), this._setCanvasOutputVisible(!v)) : !d && g && this._drawCanvasFallbackFrame(o, f);
			let e = c || d || v;
			this._renderLightBackgroundContrast(o, u && !e), u && !e && (this._canvasBoundsScope = {
				valid: !0,
				ready: !1,
				scale: o,
				dpr: this.dpr,
				width: this.canvas.width,
				height: this.canvas.height
			}), m ? this._drawCachedSoftwareBloomFrame(o) || (this._drawCanvasFallbackFrame(o, !0, !1), this._renderLightBackgroundContrast(o, !1)) : !c && u && this._hasVisibleEffects() ? this._renderSoftwareBloom(o) : !c && d && this._hasVisibleEffects() ? this._renderWebGL2Bloom(o) : !c && d && this.webglBloomRenderer?.clear(), this._finalizeCanvasOverlayAlpha(o);
		} catch (e) {
			console.error("[BAClickFX] render error:", e), p && (this._setCanvasSceneVisible(!1), this._setCanvasOutputVisible(!0));
		} finally {
			this.renderingFrame = !1, i(y, b, x, S), this._canvasBoundsScope = C;
			try {
				w && this.context.restore();
			} finally {
				this._endCanvasTextureFrame(T);
			}
		}
		this._flushCompositingMountRefresh(), this._hasVisibleEffects() ? this._requestRender() : (this.lastFrameTime = null, this._releaseSoftwareBloomFrame(), this._scheduleSoftwareBloomRelease(), this._scheduleGpuFrameRelease());
	}
	boom(e = this.width / 2, t = this.height / 2) {
		this.destroyed || this.paused || !this.config.clickEnabled || (this._spawnClick(f(Number(e) || 0, 0, this.width), f(Number(t) || 0, 0, this.height)), this._requestRender());
	}
	_applyThemeColor(e) {
		let t = Sn(e, Wt);
		this._gradientEnergyCache = /* @__PURE__ */ new WeakMap(), this.config.themeColor = t, this._themeVersion++, this._themeHueShift = ir(t), this._relativeOklchTheme = this.config.themeColorMode === "relative-oklch" ? Jn(t) : null;
	}
	setCompositingReference(e, t = {}) {
		if (this.destroyed) return !1;
		let n = t.fit ?? "cover";
		if (n !== "cover" || e !== null && !Vc(e)) return !1;
		let r = this.compositingReferenceSource, i = this.compositingReferenceFit, a = this.webgpuEffectVisible || this.webglEffectVisible || this.webglBloomVisible || this.canvasSceneVisible;
		return this._applyCompositingReferenceToRenderers(e, n, r, i, a) ? (this.compositingReferenceSource = e, this.compositingReferenceFit = n, this._releaseSoftwareBloomFrame(), this._requestCompositingMountRefresh(), e !== null && (this.webgpuEffectUnavailable = !1, this.webglEffectUnavailable = !1, this.webglBloomUnavailable = !1, this.canvasSceneUnavailable = !1), a && (this._invalidateSceneBackgroundOutputs(), this._flushCompositingMountRefresh()), e === null && (this.canvasSceneRenderer?.releaseFrameResources(), this._releaseNativeClickBloomSurface()), this._requestRender(), !0) : !1;
	}
	getConfig() {
		let e = this._resolveHostCompositingState();
		return {
			...this.config,
			...e,
			resolvedEffectBackend: this.resolvedEffectBackend,
			resolvedBloomBackend: this.resolvedBloomBackend,
			resolvedWebGPUOutputMode: this._getResolvedWebGPUOutputMode(),
			unity: structuredClone(W)
		};
	}
};
function Gc(e, t = {}) {
	let { nextConfig: n, ...r } = Nc(e, {
		baseline: W,
		schemaVersion: t.schemaVersion ?? 2,
		strict: t.strict === !0
	});
	return r;
}
//#endregion
export { Wc as BAClickFX, Wc as default, a as BLOOM_BACKEND_CHANGE_EVENT, rn as CONFIG, Wt as DEFAULT_THEME_COLOR, Gt as DEFAULT_THEME_COLOR_MODE, o as EFFECT_BACKEND_CHANGE_EVENT, nn as FX_PARAM_MIGRATIONS, tn as FX_PARAM_SCHEMA, Jt as FX_PARAM_SCHEMA_VERSION, Rc as HOST_COMPOSITING_CHANGE_EVENT, qt as SIZE_CORRECTION, W as UNITY_FX_TOUCH, Gc as applyFxParamPatch, An as createConfig };
