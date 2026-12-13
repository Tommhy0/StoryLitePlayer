'use strict';
// Optional offline command-line compiler for either distribution. Requires Node 20+.
const fs=require('node:fs'),path=require('node:path'),{File}=require('node:buffer');
const formats=require('../web/formats.js'),compiler=require('../web/compiled.js');
async function run(input,output){
 if(!input)throw Error('node windows/compile.cjs source.aap2 [output.slstory]');
 const bytes=fs.readFileSync(input);
 const file=new File([bytes],path.basename(input));
 if(/\.slstory$/i.test(input)){
  const pack=await formats.open(file);
  if(pack.index)for(const key of pack.index.keys())await pack.json(key);
  if(pack.episode&&pack.meta.episodes)for(const i of pack.meta.episodes.keys())await pack.episode(i);
  console.log('OK',pack.meta.title,pack.index?.size||pack.meta.episodes?.length||0);return;
 }
 const meta=/\.json$/i.test(input)?JSON.parse(bytes.toString('utf8').replace(/^\uFEFF/,'')):(await formats.open(file)).meta;
 const data=await compiler.compile(meta);
 const check=await formats.open(new File([data],'verify.slstory'));
 for(const i of check.meta.episodes.keys())await check.episode(i);
 const target=output||input.replace(/\.[^.]+$/,'.slstory');
 if(!/\.slstory$/i.test(target))throw Error('Expected .slstory output');
 fs.writeFileSync(target,new Uint8Array(await data.arrayBuffer()),{flag:'wx'});
 console.log('OK',target,check.meta.episodes.length,data.size);
}
run(...process.argv.slice(2)).catch(e=>{console.error(e.message);process.exitCode=1});
