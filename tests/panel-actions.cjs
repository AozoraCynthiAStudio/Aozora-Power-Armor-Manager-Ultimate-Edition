// Offline logic check only. Use the panel's AS3 method bodies with mocked GFx controls.
const fs=require('node:fs'),assert=require('node:assert/strict'),vm=require('node:vm');
const source=fs.readFileSync(__dirname+'/../src/as3/aozora/powerarmor/PowerArmorPanel.as','utf8').replaceAll('\r','');
const dummy=()=>{};
const p=vm.createContext({localText:t=>t,renameHint:{},editing:true,editor:{
  text:'',get length(){return this.text.length},
  replaceText(a,b,s){this.text=this.text.slice(0,a)+s+this.text.slice(b)},
  setSelection(a,b){this.selectionBeginIndex=a;this.selectionEndIndex=b}
}});
for(const name of ['splitsPair','paintRenameSelection','cacheRenameSelection','SelectAllRename','CopySucceeded','CopySelection','ClipboardError','HandlePaste','replaceRenameText','removeCharacter','mainAction','mainFourthAction','primaryBindingBlock','confirm','submitAction','drawDeploymentFooter','cancelDeployment']){
  const index=source.indexOf('function '+name+'(');
  assert(index>=0,name);
  const code=source.slice(index,source.indexOf('\n        }',index)+10)
    .replace(/:(String|int|Boolean|MouseEvent|Event|Graphics|Number|Rectangle|void|Object|Array|TextField)\b/g,'')
    .replace(/(BGSCodeObj\.\w+) is Function/g,'typeof $1=="function"');
  vm.runInContext(code,p);
}
const e=p.editor;
let rects=[];
Object.assign(p,{paintedStart:-1,paintedEnd:-1,paintedScroll:-1,paintedText:'',
  renameSelection:{graphics:{clear(){rects=[]},lineStyle:dummy,beginFill:dummy,endFill:dummy,drawRect(...rect){rects.push(rect)}}}});
Object.assign(e,{x:63,y:231,width:239,height:22,scrollH:0,textWidth:190,
  getCharBoundaries(i){return {left:2+i*10,right:12+i*10}}});
p.stage={focus:null};
assert.equal(p.SelectAllRename(),false);
e.text='X-01 青空动力甲 日本語 한글 Привет';
e.setSelection(e.length,e.length);
assert.equal(p.CopySelection(),'');
assert.match(p.renameHint.text,/Select text/);
assert.equal(p.SelectAllRename(),true);
assert.equal(p.stage.focus,e);
assert.deepEqual(rects,[[64,230,192,24],[58,224,249,34]]);
e.scrollH=60;e.textWidth=295;p.paintRenameSelection();
assert.deepEqual(rects[0],[63,230,238,24]);
e.scrollH=0;e.textWidth=190;
assert.equal(p.CopySelection(),e.text);
p.CopySucceeded();assert.match(p.renameHint.text,/Copied/);
p.HandlePaste('Second');assert.equal(e.text,'Second');p.paintRenameSelection();assert.deepEqual(rects,[]);
assert.equal(p.CopySelection(),'');
p.editing=false;assert.equal(p.SelectAllRename(),false);p.editing=true;
e.text='a机甲z';e.setSelection(1,3);p.paintRenameSelection();assert.deepEqual(rects,[[74,230,22,24]]);
assert.equal(p.CopySelection(),'机甲');
p.HandlePaste('日한Я');assert.equal(e.text,'a日한Яz');assert.equal(e.selectionEndIndex,4);
assert.equal(p.CopySelection(),'');
p.HandlePaste('');assert.equal(e.text,'a日한Яz');
e.text='X'.repeat(47);e.setSelection(47,47);p.HandlePaste('😀');assert.equal(e.length,47);
p.HandlePaste('中字');assert.equal(e.text,'X'.repeat(47)+'中');assert.match(p.renameHint.text,/clipped/);
e.setSelection(46,48);p.HandlePaste('😀');assert.equal(e.length,48);p.removeCharacter();assert.equal(e.length,46);
e.text='😀X';e.setSelection(0,0);p.removeCharacter(true);assert.equal(e.text,'X');
let calls,footer,locked;
Object.assign(p,{editing:false,int:Number,selected:0,MUTED:0,IVORY:0,displayTargetName:dummy,displaySlotName:dummy,
  createModal(){p.overlay={}},makeText:dummy,fit:dummy,cancelConfirmation:dummy,close:dummy,
  drawModalFooter(items){footer=items},BGSCodeObj:{TargetLock(b){locked=b},Action(...args){calls.push(args);return true},CancelDeployment(id){calls.push(id)}}});
for(const pref of [undefined,true,false,0])for(const [state,id] of [[0,1],[1,2],[2,3],[3,6],[0,4],[2,5]]){
  calls=[];locked=false;footer=null;p.overlay=null;p.pending=false;
  p.snapshot={ready:true,session:9,confirmRoutine:pref,targetID:1,cancelDeploymentRequest:32};
  p.slots=[{number:1,revision:42,state}];
  if(id===4||id===5)p.mainFourthAction();else p.mainAction();
  assert.equal(locked,true);
  const quick=pref===false&&id<=3;
  assert.equal(calls.length,quick?1:0);
  if(!quick){assert.equal(footer[0].label,'CONFIRM');footer[0].fn()}
  p.submitAction();
  assert.deepEqual(calls,[[id,1,42,9]]);
  if(id===2){assert.equal(footer[0].label,'CANCEL DEPLOYMENT');footer[0].fn();assert.equal(calls[1],32)}
}
console.log('PASS panel selection, clipping, surrogate deletion, 24 confirmation cases, single submission and deployment cancellation');
