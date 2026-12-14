const fs=require('fs'),z=require('zlib');
const [file,mode,plugin]=process.argv.slice(2);
const ids=[0x0015FF5E,0x00165597];
function records(path, wanted) {
  const b=fs.readFileSync(path), found=new Map();
  for(let i=0;i+24<=b.length;) {
    const sig=b.toString('ascii',i,i+4),size=b.readUInt32LE(i+4);
    if(sig==='GRUP') { i+=b.toString('ascii',i+8,i+12)==='EXPL'?24:size; continue; }
    const id=b.readUInt32LE(i+12);
    if(sig==='EXPL'&&wanted.includes(id)) {
      const header=Buffer.from(b.subarray(i,i+24));
      let data=Buffer.from(b.subarray(i+24,i+24+size));
      if(header.readUInt32LE(8)&0x40000) {
        data=z.inflateSync(data.subarray(4));
        header.writeUInt32LE(header.readUInt32LE(8)&~0x40000,8);
        header.writeUInt32LE(data.length,4);
      }
      found.set(id,{header,data});
    }
    i+=24+size;
  }
  return wanted.map(id=>{if(!found.has(id))throw Error('Missing EXPL '+id.toString(16));return found.get(id);});
}
const clones=records(file,ids).map(({header,data},i)=>{
  let cleared=false;
  for(let p=0;p+6<=data.length;) {
    const sig=data.toString('ascii',p,p+4),n=data.readUInt16LE(p+4);
    if(sig==='DATA') {
      if(n!==84 || p+6+n>data.length)throw Error('Unexpected EXPL DATA layout');
      data.writeFloatLE(0,p+6+28);
      cleared=true;
    }
    p+=6+n;
  }
  if(!cleared)throw Error('Missing EXPL DATA');
  header.writeUInt32LE(0x01000805+i,12);
  return Buffer.concat([header,data]);
});
if(mode==='verify') {
  records(plugin,[0x01000805,0x01000806]).forEach(({header,data},i)=>{
    if(!Buffer.concat([header,data]).equals(clones[i]))throw Error('Institute EXPL differs from vanilla beyond FormID and damage');
  });
  console.log('PASS: both Institute bursts match Fallout4.esm except local FormID and zero damage.');
} else console.log(Buffer.concat(clones).toString('base64'));
