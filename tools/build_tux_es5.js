const esbuild = require('esbuild');
const swc = require('@swc/core');
const fs = require('fs');

const bundled = esbuild.buildSync({
  entryPoints: ['tools/tux_entry.tsx'],
  bundle: true,
  format: 'iife',
  target: 'es2020',
  alias: { react: './tools/react_shim.js' },
  write: false
}).outputFiles[0].text;

const es5 = swc.transformSync(bundled, {
  jsc: { parser: { syntax: 'ecmascript' }, target: 'es5' }
}).code;

fs.writeFileSync('tools/tux_bundle.js', es5, 'utf8');
console.log('[+] SWC lowered bundle to ES5: ' + es5.length + ' bytes');