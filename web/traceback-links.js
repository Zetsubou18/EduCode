'use strict';
function installTracebackLinks(term,openFile){
 let decorations=[],markers=[],signature='',hovered='';
 function logicalLine(y){
  const buffer=term.buffer.active;
  while(y>0&&buffer.getLine(y)&&buffer.getLine(y).isWrapped)y--;
  const start=y;let text='',positions=[];
  do {
   const line=buffer.getLine(y);if(!line)break;
   const end=line.translateToString(true).length;
   let rowText='';
   for(let x=0;x<term.cols;x++){
    const cell=line.getCell(x);if(!cell||cell.getWidth()===0)continue;
    const chars=cell.getChars()||' ';
    for(let i=0;i<chars.length;i++)positions.push({x:x+1,y:y+1});
    rowText+=chars;
   }
   if(buffer.getLine(y+1)&&buffer.getLine(y+1).isWrapped)text+=rowText;
   else {positions.length-=rowText.length-end;text+=rowText.slice(0,end);}
   y++;
  }while(buffer.getLine(y)&&buffer.getLine(y).isWrapped);
  return {start,next:y,text,positions};
 }
 function traceback(y){
  const logical=logicalLine(y),match=/^\s*File "([^"\r\n]+)", line (\d+)/.exec(logical.text);
  if(!match||match[1].startsWith('<'))return null;
  const offset=logical.text.indexOf('"')+1,start=logical.positions[offset],end=logical.positions[offset+match[1].length-1];
  if(!start||!end)return null;
  const source=logicalLine(logical.next),caret=logicalLine(source.next);
  const caretStart=/^\s*[~^]+\s*$/.test(caret.text)?caret.text.search(/[~^]/):-1;
  return {path:match[1],line:Number(match[2]),column:caretStart<0?1:Math.max(1,caretStart-source.text.search(/\S/)+1),source:source.text.trim(),range:{start,end},key:logical.start+':'+match[1]};
 }
 function paint(){
  const buffer=term.buffer.active,links=[];
  for(let y=buffer.viewportY;y<Math.min(buffer.length,buffer.viewportY+term.rows);y++){
   const link=traceback(y);if(link&&!links.some(item=>item.key===link.key))links.push(link);
  }
  const next=JSON.stringify([term.cols,hovered,links.map(link=>[link.key,link.range])]);if(next===signature)return;signature=next;
  decorations.forEach(d=>d.dispose());markers.forEach(m=>m.dispose());decorations=[];markers=[];
  for(const link of links){
   for(let y=link.range.start.y;y<=link.range.end.y;y++){
    const x=y===link.range.start.y?link.range.start.x-1:0;
    const width=(y===link.range.end.y?link.range.end.x:term.cols)-x;
    const marker=term.registerMarker(y-1-(buffer.baseY+buffer.cursorY));if(!marker)continue;markers.push(marker);
    const decoration=term.registerDecoration({marker,x,width,foregroundColor:hovered===link.key?'#79b8ff':'#b79bea'});if(decoration)decorations.push(decoration);
   }
  }
 }
 term.registerLinkProvider({provideLinks(y,callback){
  const link=traceback(y-1);
  callback(link?[{text:link.path,range:link.range,decorations:{pointerCursor:true,underline:true},
   activate(){if(!term.hasSelection())openFile(link.path,link.line,link.column,link.source);},
   hover(){hovered=link.key;paint();},leave(){hovered='';paint();}}]:[]);
 }});
 let scheduled=false;
 term.onRender(()=>{if(!scheduled){scheduled=true;requestAnimationFrame(()=>{scheduled=false;paint();});}});
 return {traceback,refresh:paint};
}
