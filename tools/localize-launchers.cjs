const fs=require('fs');
const [input,output]=process.argv.slice(2);
const names=new Map([
  [0x01000807,['ALCH','青空动力甲 · 仓库']],
  [0x01000808,['ALCH','青空动力甲 · 部署／收回主甲']],
  [0x01000809,['MGEF','打开动力甲仓库']],
  [0x0100080a,['MGEF','部署或收回主动力甲']]
]);
function rewrite(buf,replacements,changed) {
  const chunks=[];
  for(let i=0;i<buf.length;){
    if(i+24>buf.length)throw Error('Truncated record');
    const head=Buffer.from(buf.subarray(i,i+24));
    const sig=head.toString('ascii',0,4),size=head.readUInt32LE(4);
    const group=sig==='GRUP',end=group?i+size:i+24+size;
    if(end<i+24||end>buf.length)throw Error('Invalid record size');
    let body=buf.subarray(i+24,end);
    const id=head.readUInt32LE(12),replacement=replacements.get(id);
    if(group){
      body=rewrite(body,replacements,changed);head.writeUInt32LE(body.length+24,4);
    }else if(replacement){
      if(sig!==replacement[0]||(head.readUInt32LE(8)&0x40000))throw Error('Unexpected launcher record');
      const subs=[];
      for(let p=0;p<body.length;){
        if(p+6>body.length)throw Error('Truncated subrecord');
        const sub=Buffer.from(body.subarray(p,p+6)),n=sub.readUInt16LE(4);
        if(p+6+n>body.length)throw Error('Invalid subrecord size');
        let value=body.subarray(p+6,p+6+n);
        if(sub.toString('ascii',0,4)==='FULL'){
          if(changed.has(id))throw Error('Duplicate launcher name');
          changed.set(id,[sig,value]);
          value=replacement[1];sub.writeUInt16LE(value.length,4);
        }
        subs.push(sub,value);p+=6+n;
      }
      body=Buffer.concat(subs);head.writeUInt32LE(body.length,4);
    }
    chunks.push(head,body);i=end;
  }
  return Buffer.concat(chunks);
}
for(const v of names.values())v[1]=Buffer.from(v[1]+'\0','utf8');
const original=fs.readFileSync(input),saved=new Map();
const localized=rewrite(original,names,saved);
if(saved.size!==names.size||!rewrite(localized,saved,new Map()).equals(original))
  throw Error('CHS ESP changed data beyond the four launcher names');
fs.writeFileSync(output,localized);
console.log('PASS: CHS ESP differs only in the four launcher FULL names and their sizes.');
