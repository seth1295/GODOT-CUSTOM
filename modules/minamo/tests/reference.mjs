// node reference.mjs <path to upstream spectrum.js> <output.bin>
import fs from 'node:fs';
import {pathToFileURL} from 'node:url';
const {buildH0}=await import(pathToFileURL(process.argv[2]));
let t=2*Math.PI;
let data=buildH0(256,[{L:250,kMin:0,kMax:t*6/37},{L:37,kMin:t*6/37,kMax:t*6/7.3},{L:7.3,kMin:t*6/7.3,kMax:1e9}],{windSpeed:5,fetch:20000,windDir:100*t/360,swellHeight:.22,swellLength:55,swellDir:t/3,amplitude:1});
fs.writeFileSync(process.argv[3],Buffer.from(data.buffer));
