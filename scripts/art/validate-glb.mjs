// Runs the Khronos glTF validator on every .glb in the folders given, and fails on any error.
// Used by .github/workflows/relay-art.yml; needs `npm i gltf-validator` where it runs.
//   node scripts/art/validate-glb.mjs <folder> [folder ...]
import { readdirSync, readFileSync } from "node:fs";
import { join, resolve, sep } from "node:path";
import { createRequire } from "node:module";

const validator = createRequire(join(process.cwd(), "package.json"))("gltf-validator");
let files = 0, failed = 0;
for (const dir of process.argv.slice(2)) {
  for (const name of readdirSync(dir).filter((n) => n.endsWith(".glb")).sort()) {
    files++;
    const report = await validator.validateBytes(new Uint8Array(readFileSync(join(dir, name))), {
      maxIssues: 20,
      // Godot's models name the pictures beside them: those must be there and be pictures. Nothing outside the folder is read.
      externalResourceFunction: async (uri) => {
        const file = resolve(dir, decodeURIComponent(uri));
        if (!file.startsWith(resolve(dir) + sep)) throw new Error(`${uri} is outside the folder`);
        return new Uint8Array(readFileSync(file));
      },
    });
    const { numErrors, numWarnings, messages } = report.issues;
    if (numErrors > 0) {
      failed++;
      console.log(`FAIL ${dir}/${name}: ${numErrors} errors, ${numWarnings} warnings`);
      for (const m of messages.filter((m) => m.severity === 0)) console.log(`  ${m.code} ${m.pointer ?? ""} ${m.message}`);
    } else {
      console.log(`ok   ${dir}/${name}${numWarnings ? ` (${numWarnings} warnings: ${[...new Set(messages.filter((m) => m.severity === 1).map((m) => m.code))].join(", ")})` : ""}`);
    }
  }
}
console.log(`${files} files, ${failed} with errors`);
if (files === 0 || failed > 0) process.exit(1);
