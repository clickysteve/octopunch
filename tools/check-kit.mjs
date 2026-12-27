// Opens a kit that Octo Punch wrote with slopfactory-core's own reader:  node tools/check-kit.mjs <slopfactory-core>/dist/kits.js <kit> [copy to write back]
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
const [core, file, back] = process.argv.slice(2);
const { readKitArchive, writeKitArchive } = await import(pathToFileURL(resolve(core)).href);
const kit = await readKitArchive(new Uint8Array(readFileSync(file)));
const data = kit.kit ?? kit.data ?? kit;
if (data.name !== 'Test Kit' || data.instruments.length !== 8) { console.error('FAILED: not the kit that was saved', data.name, data.instruments?.length); process.exit(1); }
console.log(`ok      slopfactory-core reads it: ${data.name}, ${data.instruments.map((i) => i.role).join(' ')}, ${kit.samples.length} samples`);
if (back) writeFileSync(back, writeKitArchive(data, kit.samples, { app: 'check-kit' }));
// And one with things in it that Octo Punch can't play, after a trip through Octo Punch: ten drums' worth, and nobody's notes lost.
const other = resolve(file, '../strangers.kit.zip');
if (existsSync(other)) {
  const { kit: it, samples } = await readKitArchive(new Uint8Array(readFileSync(other))).then((k) => ({ kit: k.kit ?? k.data ?? k, samples: k.samples }));
  const find = (role) => it.instruments.find((i) => i.role === role);
  if (samples.length !== 14 || find('kick')?.ext?.downbeat?.step !== 7 || find('ride')?.ext?.['the-breakery']?.pan !== 0.25 || !find('x:cow-bell')) { console.error('FAILED: something was lost from a kit made elsewhere', samples.length, it.instruments.map((i) => i.role)); process.exit(1); }
  console.log(`ok      and a kit from elsewhere, ${samples.length} samples, nothing lost`);
}
