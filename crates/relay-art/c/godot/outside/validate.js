// node validate.js <folder> ue,god [recipe,recipe ..]: every .glb of exports.py's folder through Khronos' validator (npm i gltf-validator; NODE_PATH=<its node_modules>),
// and what it says by its codes. Ends 1 where it finds an error.
const fs=require('fs'),path=require('path'),v=require('gltf-validator');
const top=process.argv[2],kinds=process.argv[3].split(','),only=process.argv[4];
(async()=>{const by={};let files=0,bad=0;const sev=['error','warning','info','hint'];
for(const r of fs.readdirSync(top).sort()){ if(only&&!only.split(',').includes(r))continue; for(const k of kinds){const d=path.join(top,r,k);if(!fs.existsSync(d))continue;
 for(const f of fs.readdirSync(d)){if(!f.endsWith('.glb'))continue;files++;
  const b=new Uint8Array(fs.readFileSync(path.join(d,f)));
  let rep;try{rep=await v.validateBytes(b,{uri:f,maxIssues:0,externalResourceFunction:u=>new Promise((ok,no)=>{fs.readFile(path.join(d,decodeURIComponent(u)),(e,x)=>e?no(e.toString()):ok(new Uint8Array(x)))})})}catch(e){rep={issues:{messages:[{code:'THROWN',severity:0,message:String(e),pointer:''}]}}}
  let worst=9;const seen=new Set();
  for(const m of rep.issues.messages){worst=Math.min(worst,m.severity);const c=sev[m.severity]+' '+m.code;const e=by[c]=by[c]||{n:0,files:0,ex:[]};e.n++;if(!seen.has(c)){seen.add(c);e.files++;if(e.ex.length<4)e.ex.push(`${r}/${k}/${f} ${m.pointer}: ${m.message}`)}}
  if(worst<2)bad++;
 }}}
console.log(`${files} files, ${bad} with an error or a warning`);
process.exitCode=Object.keys(by).some(c=>c.startsWith('error'))?1:0;
for(const c of Object.keys(by).sort())console.log(`${c}: ${by[c].n} in ${by[c].files} files\n   `+by[c].ex.join('\n   '));
})();
