const fs=require("node:fs"),path=require("node:path"),{TextDecoder}=require("node:util");
function read(file) {
  const bytes=fs.readFileSync(file);
  if(!bytes.length || bytes.length>1048576)throw Error("Empty or oversized file: "+file);
  const wide=bytes[0]===255 && bytes[1]===254;
  const text=new TextDecoder(wide?"utf-16le":"utf-8",{fatal:true}).decode(bytes);
  if(text.includes("\0"))throw Error("Expected UTF-16LE with BOM or UTF-8: "+file);
  const entries=new Map();
  for(const [i,line] of text.split(/\r\n?|\n/).entries()) {
    if(!line.trim())continue;
    const [k,v,...extra]=line.split("\t");
    if(!/^\$APMU_[A-Z0-9_]+$/.test(k)||!v?.trim()||extra.length) throw Error(file+" line "+(i+1)+": expected KEY<TAB>VALUE");
    if(entries.has(k))throw Error("Duplicate: "+k);
    entries.set(k,v);
  }
  if(!entries.size) throw Error("No translation keys");
  return entries;
}
try {
  const [lang,input,folder]=process.argv.slice(2);
  if(!/^[a-z]{2,3}([-_][a-z0-9]{2,8})?$/i.test(lang||"") || !input)throw Error("Usage: node check.cjs ru translated.txt [output-folder]");
  const en=read(path.join(__dirname,"AozoraPowerArmorManager_en.txt")),local=read(input);
  const missing=[...en.keys()].filter(k=>!local.has(k)),extra=[...local.keys()].filter(k=>!en.has(k));
  if(extra.length)throw Error("Unknown keys: "+extra.join(", "));
  console.log("Template: "+en.size+"   Supplied: "+local.size+"   Missing: "+missing.length);
  if(missing.length)console.log("Missing: "+missing.join(", "));
  if(!folder && missing.length)process.exitCode=1;
  if(folder){
    const file=path.join(folder,"Interface","Translations","AozoraPowerArmorManager_"+lang.toLowerCase()+".txt");
    const text="\ufeff"+[...en].map(([k,v])=>k+"\t"+(local.get(k)??v)).join("\r\n")+"\r\n";
    const bytes=Buffer.from(text,"utf16le");
    if(bytes.length>1048576)throw Error("Output exceeds 1 MiB");
    fs.mkdirSync(path.dirname(file),{recursive:true});
    fs.writeFileSync(file,bytes,{flag:"wx"});
    console.log("UTF-16LE BOM, missing entries filled from English: "+file);
  }
} catch(e) {console.error(e.message);process.exitCode=1}
