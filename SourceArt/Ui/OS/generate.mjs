// Renders the BINUX shell's images (a Linux-desktop parody: dark top bar, aubergine wallpaper,
// flat dark panels, orange accent). Same pipeline as SourceArt/Ui/Mail/generate.mjs.
// Run: npm install && node generate.mjs  → PNGs in ./png, imported into /Game/Ui/Computer/Textures.
// Box images are 9-slice: drawn at 2x, use the margin printed in manifest.json.
import { Resvg } from '@resvg/resvg-js';
import { mkdirSync, writeFileSync } from 'node:fs';

const C = {
  plumDeep: '#2a0a24', plum: '#4b1a3f', plumLight: '#7a3560', glow: '#c25a2c',
  bar: '#1b1b1d', barLine: '#38383c', panel: '#2d2d30', panelLine: '#46464b',
  field: '#1d1d20', fieldLine: '#4e4e54', button: '#3c3c41', buttonHover: '#4a4a50', buttonPress: '#2a2a2e',
  accent: '#e0762b', danger: '#c7432b', tileHover: '#ffffff1c', tileSelected: '#ffffff2e',
  titlebar: '#323236', frame: '#262629', frameLine: '#4a4a4f',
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

// Rounded box. Stroke sits inside the bounds.
function box({ fill, stroke, r = 4 }, w = 24, h = 24) {
  const s = stroke ? `stroke="${stroke}" stroke-width="1"` : '';
  return `<rect x="0.5" y="0.5" width="${w - 1}" height="${h - 1}" rx="${r}" fill="${fill ?? 'none'}" ${s}/>`;
}

// Wallpaper: aubergine gradient with a warm glow low on the screen and a faint circle motif
render('T_OS_Wallpaper', 480, 270,
  `<defs>
     <linearGradient id="b" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="${C.plumLight}"/><stop offset="0.45" stop-color="${C.plum}"/><stop offset="1" stop-color="${C.plumDeep}"/></linearGradient>
     <radialGradient id="g" cx="0.85" cy="1.05" r="0.7"><stop offset="0" stop-color="${C.glow}" stop-opacity="0.55"/><stop offset="1" stop-color="${C.glow}" stop-opacity="0"/></radialGradient>
   </defs>
   <rect width="480" height="270" fill="url(#b)"/>
   <rect width="480" height="270" fill="url(#g)"/>
   <g fill="none" stroke="#ffffff" stroke-opacity="0.05" stroke-width="1.2">
     <circle cx="395" cy="215" r="60"/><circle cx="395" cy="215" r="96"/><circle cx="395" cy="215" r="140"/>
   </g>`);

// Login card (9-slice panel, flat dark with a thin edge)
render('T_OS_Panel', 32, 32, box({ fill: C.panel, stroke: C.panelLine, r: 10 }, 32, 32), 0.3125);
// Password field (9-slice)
render('T_OS_Field', 24, 24, box({ fill: C.field, stroke: C.fieldLine, r: 4 }), 0.25);
render('T_OS_Field_Focused', 24, 24, box({ fill: C.field, stroke: C.accent, r: 4 }), 0.25);
// Buttons (9-slice)
render('T_OS_Button_Normal', 24, 24, box({ fill: C.button, stroke: C.panelLine, r: 4 }), 0.25);
render('T_OS_Button_Hovered', 24, 24, box({ fill: C.buttonHover, stroke: C.accent, r: 4 }), 0.25);
render('T_OS_Button_Pressed', 24, 24, box({ fill: C.buttonPress, stroke: C.accent, r: 4 }), 0.25);
// Top bar strip: dark, bottom divider line (the OS puts it at the top of the screen)
render('T_OS_Taskbar', 24, 24,
  `<rect width="24" height="24" fill="${C.bar}"/><rect y="23" width="24" height="1" fill="${C.barLine}"/>`,
  [0, 0, 0, 0.0417]);
// Window frame (9-slice, 8px corners) and title bar (top strip)
render('T_OS_Window_Frame', 24, 24, box({ fill: C.frame, stroke: C.frameLine, r: 8 }), 0.3);
render('T_OS_Window_Titlebar', 24, 24,
  `<rect width="24" height="24" fill="${C.titlebar}"/><rect y="23" width="24" height="1" fill="${C.frameLine}"/>`,
  [0.25, 0.25, 0.25, 0]);
// Window close button hover: round red-orange
render('T_OS_Close_Hovered', 24, 24, box({ fill: C.danger, r: 12 }), 0.45);
// Desktop icon tile states (9-slice)
render('T_OS_Tile_Normal', 24, 24, box({}), 0.25);
render('T_OS_Tile_Hovered', 24, 24, box({ fill: '#ffffff', op: 0.11, r: 6 }), 0.3);
render('T_OS_Tile_Selected', 24, 24, box({ fill: C.tileSelected, stroke: '#ffffff40', r: 6 }), 0.3);
// Login avatar disc with a user silhouette
render('T_OS_Avatar', 96, 96,
  `<circle cx="48" cy="48" r="47" fill="${C.button}" stroke="${C.panelLine}" stroke-width="1.5"/>
   <g fill="#c9c9cf"><circle cx="48" cy="38" r="15"/><path d="M18 82c3-18 15-26 30-26s27 8 30 26a47 47 0 0 1-60 0z"/></g>`);

// Icons: white strokes, tinted in UMG
const icon = (name, d, size = 24) => render(name, size, size,
  `<g fill="none" stroke="#ffffff" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">${d}</g>`);
icon('T_OS_Icon_Power', '<path d="M12 3v8"/><path d="M6.3 6.3a8 8 0 1 0 11.4 0"/>');
icon('T_OS_Icon_Lock', '<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>');
icon('T_OS_Icon_User', '<circle cx="12" cy="8" r="4"/><path d="M4 21a8 8 0 0 1 16 0"/>');
icon('T_OS_Icon_Terminal', '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M7 9l3 3-3 3M13 15h4"/>');
icon('T_OS_Icon_Wiki', '<path d="M4 5a2 2 0 0 1 2-2h12v16H6a2 2 0 0 0-2 2z"/><path d="M4 19V5M9 7h6M9 11h6"/>');
icon('T_OS_Icon_Monitor', '<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>');
icon('T_OS_Icon_Close', '<path d="M6 6l12 12M18 6L6 18"/>');
icon('T_OS_Icon_Eye', '<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>');

writeFileSync(new URL('manifest.json', out), JSON.stringify(manifest, null, 2));
console.log(Object.keys(manifest).length, 'images');
