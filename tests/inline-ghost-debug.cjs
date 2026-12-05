'use strict';
const {spawn}=require('child_process'),path=require('path'),fs=require('fs');
const root=path.resolve(__dirname,'..'),project=path.join(root,'.runtime/smoke-project');
fs.writeFileSync(path.join(project,'main.py'),'def ');
const app=spawn(path.join(root,'out/build/educode-qt5-release/EduCode/EduCode.exe'),[project],{
 windowsHide:true,env:{...process.env,EDUCODE_TEST_MODE:'1',QT_OPENGL:'software',QTWEBENGINE_REMOTE_DEBUGGING:'9247'}
});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
let id=0,pending=new Map(),ws;
async function connect(){
 for(let i=0;i<80;i++){try{const pages=await (await fetch('http://127.0.0.1:9247/json/list')).json(),page=pages.find(p=>p.url.includes('editor.html'));if(page){ws=new WebSocket(page.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j});ws.onmessage=e=>{const m=JSON.parse(e.data),p=pending.get(m.id);if(p){pending.delete(m.id);p(m.result)}};return;}}catch{}await sleep(100)}throw Error('no editor');
}
async function evaluate(expression){return new Promise((resolve,reject)=>{const request=++id;pending.set(request,result=>result.exceptionDetails?reject(new Error(JSON.stringify(result.exceptionDetails))):resolve(result.result.value));ws.send(JSON.stringify({id:request,method:'Runtime.evaluate',params:{expression,returnByValue:true,awaitPromise:true}}))})}
(async()=>{try{
 await connect();for(let i=0;i<80&&!await evaluate('typeof editor!=="undefined"&&typeof serverReady!=="undefined"&&serverReady&&!!editor.getModel()&&innerWidth>100');i++)await sleep(100);
 await evaluate('editor.getModel().setValue("def ");editor.setPosition({lineNumber:1,column:5});true');
 for(let i=0;i<80&&!await evaluate('inlineText.length>0');i++)await sleep(100);await sleep(300);
 await evaluate('editor.render(true);true');await sleep(100);
 console.log(await evaluate(`({inlineText,inlinePosition,inlineVersion,modelValue:editor.getModel().getValue(),modelVersion:editor.getModel().getVersionId(),layout:editor.getLayoutInfo(),ids:inlineDecorations,decorations:editor.getModel().getAllDecorations().filter(x=>x.options.description==='AI Inline Completion').map(x=>({range:x.range,description:x.options.description,after:x.options.after,afterClass:x.options.after&&x.options.after.inlineClassName})),ghostCount:editor.getDomNode().querySelectorAll('.ai-inline-ghost').length,ghostHtml:[...editor.getDomNode().querySelectorAll('.ai-inline-ghost')].map(x=>x.outerHTML),lineHtml:editor.getDomNode().querySelector('.view-lines').innerHTML})`));
 }finally{app.kill()}
})().catch(e=>{console.error(e);app.kill();process.exitCode=1});
