import React from 'react';
import { TuxChaseCanvas } from '../assets/tux_source/TuxChaseCanvas';

var _G = (typeof __SC_GLOBAL__ !== 'undefined') ? __SC_GLOBAL__ : this;
var g_cfg = { scenery: 'bliss', toolMode: 'auto', speedMultiplier: 1.45, butterflyCount: 2, soundEnabled: true };

_G.window = _G;
_G.__sc_now_ms = 0;
_G.performance = { now: function() { return _G.__sc_now_ms; } };
_G.setTimeout = function() { return 1; };
_G.clearTimeout = function() {};
_G.console = { log: function(){}, warn: function(){}, error: function(){} };
_G.ResizeObserver = function(cb) { return { observe: function(){ if (cb) cb([]); }, unobserve: function(){}, disconnect: function(){} }; };
_G.addEventListener = function() {};
_G.removeEventListener = function() {};
_G.innerWidth = 800;
_G.innerHeight = 500;
if (!Math.hypot) Math.hypot = function(a, b) { return Math.sqrt(a*a + b*b); };
if (!Object.assign) {
  Object.assign = function(t) {
    for (var i = 1; i < arguments.length; i++) {
      var s = arguments[i]; if (!s) continue;
      for (var k in s) if (Object.prototype.hasOwnProperty.call(s, k)) t[k] = s[k];
    }
    return t;
  };
}
if (!Number.isFinite) Number.isFinite = function(v) { return typeof v === 'number' && isFinite(v); };
if (!Number.isNaN) Number.isNaN = function(v) { return typeof v === 'number' && isNaN(v); };
if (!Array.from) Array.from = function(a) { return Array.prototype.slice.call(a); };
_G.document = { createElement: function() { return { style: {} }; }, body: { appendChild: function() {}, removeChild: function() {} } };
_G.requestAnimationFrame = function(cb) { _G.__sc_raf = cb; return 1; };
_G.cancelAnimationFrame = function() { _G.__sc_raf = null; };
function makeAudioParam(initVal, onRamp) {
  return {
    value: initVal,
    setValueAtTime: function(v) { this.value = v; if (onRamp) onRamp(v); return this; },
    linearRampToValueAtTime: function(v) { this.value = v; if (onRamp) onRamp(v); return this; },
    exponentialRampToValueAtTime: function(v) { this.value = v; if (onRamp) onRamp(v); return this; },
    setTargetAtTime: function(v) { this.value = v; if (onRamp) onRamp(v); return this; },
    cancelScheduledValues: function() { return this; }
  };
}
_G.AudioContext = function() {
  return {
    currentTime: 0, state: 'running', resume: function() {},
    createOscillator: function() {
      var osc = {
        type: 'sine',
        frequency: makeAudioParam(440, function(v) { if (typeof sc_audio_tone === 'function') sc_audio_tone(v, 35); }),
        connect: function() {},
        start: function() { if (typeof sc_audio_tone === 'function') sc_audio_tone(osc.frequency.value, 35); },
        stop: function() {}
      };
      return osc;
    },
    createGain: function() {
      return { gain: makeAudioParam(0.2, null), connect: function() {} };
    },
    destination: {}
  };
};
_G.webkitAudioContext = _G.AudioContext;

_G.sc_tux_configure = function(scenery, tool, speed, bcount, sound) {
  g_cfg.scenery = scenery; g_cfg.toolMode = tool; g_cfg.speedMultiplier = speed; g_cfg.butterflyCount = bcount; g_cfg.soundEnabled = !!sound;
};

_G.sc_tux_tick = function(nowMs, w, h) {
  _G.__sc_now_ms = nowMs;
  if (_G.__sc_raf) { var cb = _G.__sc_raf; _G.__sc_raf = null; cb(nowMs); }
  if (React._resetHooks) React._resetHooks();
  var root = TuxChaseCanvas({
    scenery: g_cfg.scenery, toolMode: g_cfg.toolMode, speedMultiplier: g_cfg.speedMultiplier,
    butterflyCount: g_cfg.butterflyCount, soundEnabled: g_cfg.soundEnabled, interactive: true
  });
  /* Extract exact live Tux & Butterfly state computed by TuxChaseCanvas.tsx without regex string overhead */
  var flat = [];
  function flattenKids(arr) {
    if (!arr) return;
    if (Array.isArray(arr)) { for (var i = 0; i < arr.length; i++) flattenKids(arr[i]); return; }
    if (typeof arr === 'object') { flat.push(arr); if (arr.props && arr.props.children) flattenKids(arr.props.children); }
  }
  flattenKids(root && root.props ? root.props.children : null);
  var tuxNode = null, bList = [];
  for (var k = 0; k < flat.length; k++) {
    var st = flat[k].props && flat[k].props.style;
    if (st && st.transform === 'translate(-50%, -100%)') tuxNode = flat[k];
    else if (st && st.transform === 'translate(-50%, -50%)' && flat[k].props.children && flat[k].props.children.props && flat[k].props.children.props.flapPhase !== undefined) bList.push(flat[k]);
  }
  var tp = tuxNode && tuxNode.props ? tuxNode.props : {};
  var ts = tp.style || {};
  var tc = tp.children && tp.children.props ? tp.children.props : {};
  var tx = parseFloat(ts.left) || 200, ty = parseFloat(ts.top) || 430;
  var toolId = (tc.tool === 'net') ? 1 : 0;
  var actId = (tc.action === 'swatting' || tc.action === 'netting') ? 1 : ((tc.action === 'skidding') ? 2 : 0);
    /* Trigger swat/net jump whenever Tux is close to ANY butterfly! */
  var nearB = false;
  for (var bi = 0; bi < bList.length; bi++) {
    var bs = bList[bi].props && bList[bi].props.style;
    if (!bs) continue;
    var bx = parseFloat(bs.left) || 0, by = parseFloat(bs.top) || 0;
    if (Math.abs(bx - tx) < 165 && Math.abs(by - (ty - 55)) < 165) { nearB = true; break; }
  }
  if (nearB && actId === 0 && _G.__tuxScreensaver) {
    if (toolId === 1 && _G.__tuxScreensaver.triggerNet) _G.__tuxScreensaver.triggerNet();
    else if (_G.__tuxScreensaver.triggerSwat) _G.__tuxScreensaver.triggerSwat();
  }
  var b0 = bList[0] && bList[0].props ? bList[0].props : {};
  var b0s = b0.style || {}, b0c = b0.children && b0.children.props ? b0.children.props : {};
  var b1 = bList[1] && bList[1].props ? bList[1].props : {};
  var b1s = b1.style || {}, b1c = b1.children && b1.children.props ? b1.children.props : {};
  var dustArr = [], sparkArr = [];
  for (var p = 0; p < flat.length; p++) {
    var fst = flat[p].props && flat[p].props.style;
    var fcls = (flat[p].props && flat[p].props.className) || '';
    if (!fst || fst.left === undefined) continue;
    if (fcls.indexOf('rounded-full') >= 0 && dustArr.length < 24) {
      dustArr.push((parseFloat(fst.left)||0)/800.0, (parseFloat(fst.top)||0)/500.0, parseFloat(fst.width)||8, parseFloat(fst.opacity)||0.6);
    } else if (fst.backgroundColor && sparkArr.length < 32) {
      sparkArr.push((parseFloat(fst.left)||0)/800.0, (parseFloat(fst.top)||0)/500.0, parseFloat(fst.size||fst.width)||5, parseFloat(fst.opacity)||0.8);
    }
  }
  sc_draw_tux_scene(
    tx / 800.0, ty / 500.0, tc.facingRight ? 1 : 0, tc.runCycle || 0, toolId, actId, tc.actionProgress || 0,
    (parseFloat(b0s.left) || 450) / 800.0, (parseFloat(b0s.top) || 240) / 500.0, b0c.flapPhase || 0, b0c.angle || 0,
    (parseFloat(b1s.left) || 560) / 800.0, (parseFloat(b1s.top) || 190) / 500.0, b1c.flapPhase || 0, b1c.angle || 0,
    dustArr, sparkArr
  );
};