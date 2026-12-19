// Run from the repository with Node 22: node --experimental-strip-types firmware/tools/generate-face-geometry.mjs
import { writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { expressions, poses, matrixDots, transformContour } from "../../src/Companion.Web/src/features/face/faceModel.ts";
const source = new URL("../../src/Companion.Web/src/features/face/faceModel.ts", import.meta.url);
const hash = createHash("sha256").update(await (await import("node:fs/promises")).readFile(source)).digest("hex");
const contour = p => `Contour{{${p.map(([x,y])=>`Point{${x}, ${y}}`).join(", ")}}}`;
const header = `// Generated from faceModel.ts SHA256 ${hash}. Do not edit.\n#pragma once\n#include "StudioGeometry.hpp"\nnamespace koko::studio {\ninline constexpr std::array<Pose, ${expressions.length}> poses{{\n${expressions.map(e=>`    Pose{${["left","right","mouth"].map(k=>contour(poses[e][k])).join(", ")}}, // ${e}`).join("\n")}\n}};\n}\n`;
writeFileSync(new URL("../KoKoH1/src/StudioPoses.hpp",import.meta.url),header);
function signature(points) { let hash=2166136261; for(const [x,y] of points) {hash=Math.imul(hash^x,16777619)>>>0;hash=Math.imul(hash^y,16777619)>>>0;} return hash; }
const fixtures = expressions.map(e => {const p=poses[e]; const points=[...matrixDots(transformContour(p.left,101,100)),...matrixDots(transformContour(p.right,219,100)),...matrixDots(transformContour(p.mouth,160,159))];return `    {${points.length}, ${signature(points)}u}, // ${e}`;});
writeFileSync(new URL("../tests/studio_pose_fixtures.hpp",import.meta.url),`// Generated from actual React matrixDots.\n#pragma once\n#include <array>\n#include <cstdint>\nstruct PoseFixture { unsigned count; std::uint32_t hash; };\ninline constexpr std::array<PoseFixture, ${expressions.length}> fixtures{{\n${fixtures.join("\n")}\n}};\n`);
