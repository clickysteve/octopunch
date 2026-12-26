// Opens a kit that Octo Punch wrote with slopfactory-core's own reader:  node tools/check-kit.mjs <slopfactory-core>/dist/kits.js <kit> [copy to write back]
import { readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
const [core, file, back] = process.argv.slice(2);
const { readKitArchive, writeKitArchive } = await import(pathToFileURL(resolve(core)).href);
const kit = await readKitArchive(new Uint8Array(readFileSync(file)));
const data = kit.kit ?? kit.data ?? kit;
if (data.name !== 'Test Kit' || data.instruments.length !== 8) { console.error('FAILED: not the kit that was saved', data.name, data.instruments?.length); process.exit(1); }
console.log(`ok      slopfactory-core reads it: ${data.name}, ${data.instruments.map((i) => i.role).join(' ')}, ${kit.samples.length} samples`);
if (back) writeFileSync(back, writeKitArchive(data, kit.samples, { app: 'check-kit' }));
