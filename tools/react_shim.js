var _hooks = [], _hookIdx = 0, _rootRender = null, _rafCb = null;
function _resetHooks() { _hookIdx = 0; }
export function useState(init) {
  var idx = _hookIdx++;
  if (_hooks[idx] === undefined) _hooks[idx] = (typeof init === 'function') ? init() : init;
  var set = function(v) {
    var nv = (typeof v === 'function') ? v(_hooks[idx]) : v;
    if (nv !== _hooks[idx]) { _hooks[idx] = nv; }
  };
  return [_hooks[idx], set];
}
export function useRef(init) {
  var idx = _hookIdx++;
  if (_hooks[idx] === undefined) _hooks[idx] = { current: init };
  return _hooks[idx];
}
export function useEffect(fn, deps) {
  var idx = _hookIdx++;
  var prev = _hooks[idx];
  var changed = !prev || !deps || deps.some(function(d, i) { return d !== prev[i]; });
  if (changed) { _hooks[idx] = deps ? deps.slice() : []; fn(); }
}
export function useCallback(fn) { return fn; }
export function createElement(type, props) {
  var p = {};
  if (props) { for (var k in props) if (Object.prototype.hasOwnProperty.call(props, k)) p[k] = props[k]; }
  var children = [];
  for (var i = 2; i < arguments.length; i++) children.push(arguments[i]);
  if (children.length === 1) p.children = children[0];
  else if (children.length > 1) p.children = children;
  return { type: type, props: p, children: children };
}
export var Fragment = 'Fragment';
var React = { _resetHooks: _resetHooks, useState: useState, useRef: useRef, useEffect: useEffect, useCallback: useCallback, createElement: createElement, Fragment: Fragment };
export default React;