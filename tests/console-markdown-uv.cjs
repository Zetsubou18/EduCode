const {spawn,execFileSync}=require('child_process');
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),bundle=process.env.EDUCODE_TEST_BUNDLE||path.join(root,'out/build/educode-uv-release/EduCode');
const project=path.join(root,'.runtime/console-markdown-uv');fs.mkdirSync(project,{recursive:true});
const uv=path.join(root,'tools/uv/uv.exe'),python=execFileSync('python',['-c','import sys;print(sys.executable)'],{encoding:'utf8'}).trim();
if(!fs.existsSync(path.join(project,'.venv/Scripts/python.exe')))execFileSync(uv,['venv','--python',python,path.join(project,'.venv')]);
const target=path.join(project,'Ошибка с пробелами.py').replaceAll('\\','/');
fs.writeFileSync(target,'def sample():\n    t = [1]\n    print(t[3])\nsample()\n');
const traceback=`Traceback (most recent call last):\n  File "${target}", line 3, in sample\n    print(t[3])\n          ~^^^\nIndexError: list index out of range\n`;
fs.writeFileSync(path.join(project,'main.py'),'import sys\nprint("COPY TEST")\nsys.stderr.write('+JSON.stringify(traceback)+')\n');
const markdown='# Заголовок\n\n| A | B |\n|---|---|\n| 1 | **два** |\n\n1. Первый\n   - Вложенный\n\n```python\nprint("тест")\n```\n\n<details><summary>Подробнее</summary>HTML работает</details>\n\n<script>window.injected=true</script>\n\n[опасная](javascript:alert(1))';
const md=path.join(project,'README.md');fs.writeFileSync(md,markdown);
const port=Number(process.env.EDUCODE_TEST_PORT||9380),clients=[];let editor,consoleClient,originalClipboard;
const app=spawn(path.join(bundle,'EduCode.exe'),[project],{windowsHide:true,env:{...process.env,EDUCODE_TEST_MODE:'1',EDUCODE_SCREENSHOT:path.join(root,'out/console-markdown-uv.png'),EDUCODE_SCREENSHOT_DELAY:'180000',QTWEBENGINE_REMOTE_DEBUGGING:String(port),EDUCODE_LOG:path.join(root,'out/console-markdown-uv.log')}});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
class Client{
 constructor(url){this.ws=new WebSocket(url);this.next=0;this.pending=new Map();this.ready=new Promise(r=>this.ws.onopen=r);this.ws.onmessage=e=>{const m=JSON.parse(e.data);if(this.pending.has(m.id)){this.pending.get(m.id)(m);this.pending.delete(m.id);}};clients.push(this);}
 async send(method,params={}){await this.ready;return new Promise(r=>{const id=++this.next;this.pending.set(id,r);this.ws.send(JSON.stringify({id,method,params}));});}
 async eval(expression){const r=await this.send('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.result.exceptionDetails)throw Error(JSON.stringify(r.result.exceptionDetails));return r.result.result.value;}
 async wait(expression){for(let i=0;i<300;i++){if(await this.eval(expression).catch(()=>false))return;await sleep(100);}throw Error('Timeout: '+expression);}
}
async function page(part){for(let i=0;i<300;i++){try{const pages=await fetch(`http://127.0.0.1:${port}/json/list`).then(r=>r.json());const p=pages.find(p=>p.url.includes(part));if(p)return new Client(p.webSocketDebuggerUrl);}catch{}await sleep(100);}throw Error('No page '+part);}
(async()=>{try{
 editor=await page('editor.html');await editor.wait('typeof host!=="undefined"&&!!host&&!!editor');
 consoleClient=await page('terminal.html?console');await consoleClient.wait('typeof host!=="undefined"&&!!host');
 originalClipboard=await consoleClient.eval('new Promise(resolve=>host.clipboardText(resolve))');
 await editor.eval('host.setSetting("console.output","ide");host.openFile('+JSON.stringify(path.join(project,'main.py'))+');host.setRunTarget("");true');
 await editor.wait('activePath.endsWith("main.py")');
 await editor.eval('window.testErrors=[];host.error.connect(text=>testErrors.push(text));host.run();true');
 await sleep(700);
 await consoleClient.wait('Array.from({length:term.buffer.active.length},(_,i)=>term.buffer.active.getLine(i).translateToString(true)).some(s=>s.includes("IndexError"))');
 await editor.eval('host.command("test-ui-console-click 20 20");true');await sleep(150);
 await consoleClient.eval('term.selectAll();term.focus();true');
 const selected=await consoleClient.eval('term.getSelection()');assert(selected.includes('IndexError'));
 await editor.eval('host.command("test-ui-key Ctrl+C");true');await sleep(200);
 assert.equal(await consoleClient.eval('new Promise(resolve=>host.clipboardText(resolve))'),selected);console.log('PASS actual Ctrl+C copies terminal selection');
 await consoleClient.eval('host.copyText("");document.dispatchEvent(new MouseEvent("contextmenu",{clientX:40,clientY:20,bubbles:true}));menu.firstChild.click();true');await sleep(150);
 assert.equal(await consoleClient.eval('new Promise(resolve=>host.clipboardText(resolve))'),selected);console.log('PASS context-menu copy preserves selection');
 await consoleClient.eval('term.clearSelection();term.scrollToTop();true');await sleep(300);
 const link=await consoleClient.eval('Array.from({length:term.buffer.active.length},(_,i)=>tracebackLinks.traceback(i)).find(Boolean)');
 assert.equal(link.path,target);assert.equal(link.line,3);assert.equal(link.column,7);
 assert(await consoleClient.eval('[...document.querySelectorAll(".xterm-rows span")].some(element=>getComputedStyle(element).color==="rgb(183, 155, 234)")'));
 await editor.eval('host.command('+JSON.stringify('test-ui-shot '+path.join(root,'out/traceback-purple.png'))+');true');
 const point=await consoleClient.eval('(()=>{const l='+JSON.stringify(link)+',r=document.querySelector(".xterm-screen").getBoundingClientRect();return {x:r.x+(l.range.start.x+.5)*r.width/term.cols,y:r.y+(l.range.start.y-1-term.buffer.active.viewportY+.5)*r.height/term.rows};})()');
 await editor.eval('host.command('+JSON.stringify(`test-ui-console-move ${point.x} ${point.y}`)+');true');await sleep(400);
 assert(await consoleClient.eval('[...document.querySelectorAll(".xterm-rows span")].some(element=>getComputedStyle(element).color==="rgb(121, 184, 255)")'));
 await editor.eval('host.command('+JSON.stringify('test-ui-shot '+path.join(root,'out/traceback-hover.png'))+');true');
 await editor.eval('host.command('+JSON.stringify(`test-ui-console-click ${point.x} ${point.y}`)+');true');
 await editor.wait('activePath==='+JSON.stringify(target));
 assert.deepEqual(await editor.eval('editor.getPosition()'),{lineNumber:3,column:11});console.log('PASS traceback click resolves file, line and original indentation');
 await editor.eval('host.openFile('+JSON.stringify(md)+');true');await editor.wait('activePath.endsWith("README.md")');
 await editor.eval('showPreview(true);true');
 assert(await editor.eval('!!document.querySelector("#preview table")&&!!document.querySelector("#preview ol ul")&&!!document.querySelector("#preview pre code.language-python")&&!!document.querySelector("#preview details")&&!document.querySelector("#preview script")&&!window.injected'));
 console.log('PASS Markdown table, nested list, fenced code, HTML and sanitization');
 await editor.eval('host.command("test-ui-click 735 580 left");host.packages.select("colorama");true');
 const readme=await page('package-readme.html');await readme.wait('!!document.querySelector("#readme h1,#readme h2,#readme h3")');
 assert(await readme.eval('document.querySelector("#readme").innerText.includes("Colorama")'));console.log('PASS package RST browser rendering');
 await editor.wait('!host.packages.busy');
 await editor.eval('host.packages.select("requests");true');
 await editor.wait('host.packages.details.name==="requests"');
 await readme.wait('document.getElementById("readme").innerText.includes("Requests")&&!!document.querySelector("#readme h1")');
 console.log('PASS package Markdown browser rendering');
 await editor.wait('!host.packages.busy');
 await editor.eval('host.packages.install("colorama","0.4.5");true');
 await editor.wait('host.packages.installedItems.some(item=>item.name==="colorama"&&item.version==="0.4.5")');console.log('PASS uv installs into selected project');
 await editor.wait('!host.packages.busy');
 await editor.eval('host.packages.update("colorama");true');
 await editor.wait('host.packages.installedItems.some(item=>item.name==="colorama"&&item.version==="0.4.6")');console.log('PASS uv updates installed package');
 await editor.wait('!host.packages.busy');
 await editor.eval('host.packages.remove("colorama");true');await sleep(150);
 await editor.wait('!host.packages.busy&&!host.packages.installedItems.some(item=>item.name==="colorama")');console.log('PASS uv uninstalls and refreshes installed list');
 for(const query of ['requests','colorama','aiogram']){const start=Date.now();await editor.eval('host.packages.search('+JSON.stringify(query)+');true');await editor.wait('host.packages.items[0]&&host.packages.items[0].name==='+JSON.stringify(query));console.log('PASS search',query,Date.now()-start,'ms');}
 await editor.eval('host.command('+JSON.stringify('test-ui-shot '+path.join(root,'out/uv-readme.png'))+');true');
}finally{if(consoleClient&&originalClipboard!==undefined)await consoleClient.eval('host.copyText('+JSON.stringify(originalClipboard)+');true').catch(()=>{});clients.forEach(c=>c.ws.close());app.kill();}})().catch(error=>{console.error(error);process.exitCode=1;});
