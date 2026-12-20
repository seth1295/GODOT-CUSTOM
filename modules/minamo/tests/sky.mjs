// Minamo test sky import, derived from scene/world.js (MIT, LICENSE.minamo).
// Usage from the isolated reference checkout with its dependencies installed.
import { createRequire } from "node:module";
import fs from "node:fs";
import {pathToFileURL} from "node:url";
const req=createRequire(process.cwd()+"/package.json");
const THREE=await import(pathToFileURL(req.resolve("three/webgpu")));
const {EXRLoader}=await import(pathToFileURL(req.resolve("three/addons/loaders/EXRLoader.js")));
const sky=fs.readFileSync("public/assets/hdri/kloofendal_48d_partly_cloudy_puresky_4k.exr");
const tex=new EXRLoader().setDataType(THREE.FloatType).parse(sky.buffer.slice(sky.byteOffset,sky.byteOffset+sky.length));
const {width:W,height:H,data}=tex,HDRI_SCALE=2;
const row = W * 4, tmp = new Float32Array(row);
  for (let y = 0; y < H / 2; y++) {
    const a = y * row, b = (H - 1 - y) * row;
    tmp.set(data.subarray(a, a + row)); data.copyWithin(a, b, b + row); data.set(tmp, b);
  }
  for (let i = 0; i < data.length; i++) data[i] *= HDRI_SCALE;
  tex.flipY = true;
  // find the sun: brightest blob, integrate its radiance * solid angle -> irradiance, then clamp it out
  let maxL = 0;
  for (let i = 0; i < W * H; i++) maxL = Math.max(maxL, data[i * 4] * 0.2126 + data[i * 4 + 1] * 0.7152 + data[i * 4 + 2] * 0.0722);
  const thr = Math.max(maxL * 0.02, 50);
  const E = [0, 0, 0], dir = new THREE.Vector3();
  const skyIrr = [0, 0, 0];
  const lums = [];
  for (let y = 0; y < H; y++) {
    const theta = ((y + 0.5) / H) * Math.PI;   // from +Y
    const dOmega = (Math.PI / H) * ((2 * Math.PI) / W) * Math.sin(theta);
    for (let x = 0; x < W; x++) {
      const i = (y * W + x) * 4;
      const l = data[i] * 0.2126 + data[i + 1] * 0.7152 + data[i + 2] * 0.0722;
      // three.js equirect: u = atan(dir.z, dir.x) / 2pi + 0.5, v = asin(dir.y)/pi + 0.5 (flipY)
      const phi = ((x + 0.5) / W - 0.5) * 2 * Math.PI;
      const dy = Math.cos(theta), r = Math.sin(theta);
      const dx = Math.cos(phi) * r, dz = Math.sin(phi) * r;
      if (l > thr) {
        for (let k = 0; k < 3; k++) E[k] += data[i + k] * dOmega;
        dir.x += dx * l * dOmega; dir.y += dy * l * dOmega; dir.z += dz * l * dOmega;
        lums.push(i);
      }
    }
  }
  dir.normalize();
  // replace the sun pixels with the surrounding sky level
  const ring = [];
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      const i = (y * W + x) * 4;
      const l = data[i] * 0.2126 + data[i + 1] * 0.7152 + data[i + 2] * 0.0722;
      if (l > thr * 0.05 && l <= thr) ring.push(i);
    }
  const fill = [0, 0, 0];
  for (const i of ring) for (let k = 0; k < 3; k++) fill[k] += data[i + k] / ring.length;
  for (const i of lums) for (let k = 0; k < 3; k++) data[i + k] = fill[k];
  
const output=new Uint16Array(2048*1024*3);
for(let i=0;i<2048*1024;i++){
 let p=4*(Math.floor((i%2048)*W/2048)+W*Math.floor((i>>11)*H/1024));
 for(let k=0;k<3;k++) output[i*3+k]=THREE.DataUtils.toHalfFloat(data[p+k]);
}
fs.writeFileSync("../sky.rgbh",Buffer.from(output.buffer));
console.log(dir,E);

