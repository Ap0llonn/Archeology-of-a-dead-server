// Renders the world-monitor "new mail" screen shown on office stations with unread mail.
// Run: node generate-monitor.mjs  → png/T_Monitor_NewMail.png, imported into /Game/World/Components/Monitor.
// Same "Os — Style jeu" tokens as generate.mjs; drawn big and simple so it reads from across the office.
import { Resvg } from '@resvg/resvg-js';
import { mkdirSync, writeFileSync } from 'node:fs';

const C = { highlight: '#f8f4ec', base: '#e8dfcf', shadow: '#c4b59b', crevice: '#8c7b64', marrow: '#9c5a3c', ink: '#2b241c' };
const W = 1024, H = 576;
const out = new URL('./png/', import.meta.url);
mkdirSync(out, { recursive: true });

const cx = W / 2, ew = 360, eh = 250, ex = cx - ew / 2, ey = 110;
const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}">
  <rect width="${W}" height="${H}" fill="${C.base}"/>
  <rect x="24" y="24" width="${W - 48}" height="${H - 48}" rx="18" fill="${C.highlight}" stroke="${C.shadow}" stroke-width="6"/>
  <g fill="none" stroke="${C.ink}" stroke-width="22" stroke-linecap="round" stroke-linejoin="round">
    <rect x="${ex}" y="${ey}" width="${ew}" height="${eh}" rx="24" fill="${C.base}"/>
    <path d="M${ex + 6} ${ey + 30} L${cx} ${ey + 150} L${ex + ew - 6} ${ey + 30}"/>
  </g>
  <circle cx="${ex + ew}" cy="${ey}" r="56" fill="${C.marrow}" stroke="${C.highlight}" stroke-width="14"/>
  <text x="${cx}" y="${ey + eh + 110}" text-anchor="middle" font-family="Helvetica, Arial, sans-serif"
    font-size="84" font-weight="700" letter-spacing="10" fill="${C.ink}">NEW MAIL</text>
</svg>`;

const png = new Resvg(svg, { fitTo: { mode: 'original' }, font: { loadSystemFonts: true } }).render().asPng();
writeFileSync(new URL('T_Monitor_NewMail.png', out), png);
console.log('T_Monitor_NewMail.png', W, 'x', H);
