// Renders the Mail app's state images from the "Os — Style jeu" design tokens.
// Run: npm install && node generate.mjs  → PNGs in ./png, imported into /Game/Ui/Computer/Apps/Mail/Textures.
// Box images are 9-slice: drawn at 2x, use the margin printed in manifest.json.
import { Resvg } from '@resvg/resvg-js';
import { mkdirSync, writeFileSync } from 'node:fs';

const C = {
  highlight: '#f8f4ec', base: '#e8dfcf', shadow: '#c4b59b', crevice: '#8c7b64',
  marrow: '#9c5a3c', ink: '#2b241c', muted: '#5c5041', hover: '#f0e9dc', rowHover: '#efe7d9',
};
const S = 2; // render scale
const out = new URL('./png/', import.meta.url);
mkdirSync(out, { recursive: true });
const manifest = {};

function render(name, w, h, body, margin) {
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${w * S}" height="${h * S}" viewBox="0 0 ${w} ${h}">${body}</svg>`;
  const png = new Resvg(svg, { fitTo: { mode: 'original' } }).render().asPng();
  writeFileSync(new URL(`${name}.png`, out), png);
  manifest[name] = { size: [w, h], margin: margin ?? null };
}

// Rounded box with optional vertical gradient. Stroke sits inside the bounds.
function box({ fill, fill2, stroke, r = 4 }, w = 24, h = 24) {
  const id = 'g';
  const grad = fill2 ? `<defs><linearGradient id="${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${fill}"/><stop offset="1" stop-color="${fill2}"/></linearGradient></defs>` : '';
  const f = fill2 ? `url(#${id})` : (fill ?? 'none');
  const s = stroke ? `stroke="${stroke}" stroke-width="1"` : '';
  return `${grad}<rect x="0.5" y="0.5" width="${w - 1}" height="${h - 1}" rx="${r}" fill="${f}" ${s}/>`;
}
const M = 0.25; // 6px of 24 → keeps 4px corners intact

// Folder list item
render('T_Mail_Folder_Normal', 24, 24, box({}), M);
render('T_Mail_Folder_Hovered', 24, 24, box({ fill: C.hover }), M);
render('T_Mail_Folder_Selected', 24, 24, box({ fill: C.highlight, stroke: C.crevice }), M);
// Message row: bottom divider; selected adds a 3px left bar
const row = (bg, bar) => `<rect width="24" height="24" fill="${bg}"/><rect y="23" width="24" height="1" fill="${C.base}"/>` + (bar ? `<rect width="3" height="24" fill="${C.muted}"/>` : '');
render('T_Mail_Row_Normal', 24, 24, row(C.highlight), [0.25, 0, 0.25, 0.0417]);
render('T_Mail_Row_Hovered', 24, 24, row(C.rowHover), [0.25, 0, 0.25, 0.0417]);
render('T_Mail_Row_Selected', 24, 24, row(C.base, true), [0.25, 0, 0.25, 0.0417]);
// Hint callout (dashed)
render('T_Mail_Callout', 24, 24, `<rect x="0.5" y="0.5" width="23" height="23" rx="4" fill="${C.base}" stroke="${C.crevice}" stroke-dasharray="3 2"/>`, M);
// Avatar disc
render('T_Mail_Avatar', 36, 36, `<circle cx="18" cy="18" r="18" fill="${C.shadow}"/>`);
// Unread marker on message rows
render('T_Mail_UnreadDot', 8, 8, `<circle cx="4" cy="4" r="4" fill="${C.marrow}"/>`);

// Icons: white strokes, tinted in UMG (#5c5041 by default)
const icon = (name, d, size = 24) => render(name, size, size,
  `<g fill="none" stroke="#ffffff" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">${d}</g>`);
icon('T_Mail_Icon_Attachment', '<path d="M20 11l-8 8a5 5 0 0 1-7-7l8-8a3.5 3.5 0 0 1 5 5l-8 8a2 2 0 0 1-3-3l7-7"/>');
icon('T_Mail_Icon_Notebook', '<rect x="5" y="3" width="14" height="18" rx="2"/><path d="M9 7h6M9 11h6M9 15h4"/>');
icon('T_Mail_Icon_Mail', '<rect x="3" y="5" width="18" height="14" rx="2"/><path d="M3 7l9 6 9-6"/>');

writeFileSync(new URL('manifest.json', out), JSON.stringify(manifest, null, 2));
console.log(Object.keys(manifest).length, 'images');
