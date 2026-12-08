// Renders the objective HUD images (tech-terminal look; Claude Design canvas "Objective HUD",
// https://claude.ai/artifact/NXECmAtGV55rNS3CMGxS6d). Reuses the resvg install from ../OS.
// Run: node generate.mjs  → PNGs in ./png, imported into /Game/Ui/Hud/Textures.
// Box images are 9-slice: drawn at 2x, use the margin printed in manifest.json.
import { Resvg } from '../OS/node_modules/@resvg/resvg-js/index.js';
import { mkdirSync, writeFileSync } from 'node:fs';

const C = {
  panel: '#0d0f12', panelAlpha: 0.82, line: '#3a3f47', accent: '#e0762b',
  boxDone: '#1b1f24', boxDoneLine: '#5d6570', cross: '#8b939c',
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

// Panel: translucent fill, 1px outline, 14px accent brackets on each corner.
const P = 48, B = 14;
const bracket = (x, y, sx, sy) =>
  `<path d="M${x} ${y + sy * B} V${y} H${x + sx * B}" fill="none" stroke="${C.accent}" stroke-width="2" stroke-linecap="square"/>`;
render('T_Hud_Objective_Panel', P, P,
  `<rect x="0.5" y="0.5" width="${P - 1}" height="${P - 1}" fill="${C.panel}" fill-opacity="${C.panelAlpha}" stroke="${C.line}" stroke-width="1"/>` +
  bracket(1, 1, 1, 1) + bracket(P - 1, 1, -1, 1) + bracket(1, P - 1, 1, -1) + bracket(P - 1, P - 1, -1, -1),
  16 / P);

// Task boxes (14px). Open = accent outline. Done = dim box with a cross.
render('T_Hud_Check_Open', 14, 14, `<rect x="0.5" y="0.5" width="13" height="13" fill="none" stroke="${C.accent}" stroke-width="1"/>`);
render('T_Hud_Check_Done', 14, 14,
  `<rect x="0.5" y="0.5" width="13" height="13" fill="${C.boxDone}" stroke="${C.boxDoneLine}" stroke-width="1"/>` +
  `<path d="M3.5 3.5l7 7M10.5 3.5l-7 7" stroke="${C.cross}" stroke-width="1.6" stroke-linecap="square"/>`);
// Header bullet (8px accent square).
render('T_Hud_Bullet', 8, 8, `<rect width="8" height="8" fill="${C.accent}"/>`);
// 1px line used by the header rule and the strike-through (tinted in UMG).
render('T_Hud_Line', 4, 4, `<rect width="4" height="4" fill="#ffffff"/>`);

// Interact hand: replaces the crosshair over interactable objects. White with a soft dark rim so it
// reads on light walls; WBP_Hud's InteractHand image sets the overall transparency.
const hand = (color, grow) => `<g fill="${color}" stroke="${color}" stroke-linecap="round" stroke-linejoin="round">` +
  [['M25 36L21.5 16', 6.6], ['M32 34L31.5 10', 6.8], ['M39 35L41.5 14', 6.6], ['M45 40L50 23', 6], ['M25 51L12.5 36.5', 7]]
    .map(([d, w]) => `<path d="${d}" stroke-width="${w + grow}"/>`).join('') +
  `<path d="M24 36L46 37Q47 48 42.5 54Q39 58 33 58Q27 58 23.5 52Z" stroke-width="${4 + grow}"/></g>`;
render('T_Hud_Hand', 64, 64, `<g opacity="0.45">${hand('#000000', 2.4)}</g>${hand('#ffffff', 0)}`);

writeFileSync(new URL('manifest.json', out), JSON.stringify(manifest, null, 2));
console.log(Object.keys(manifest).length, 'images');
