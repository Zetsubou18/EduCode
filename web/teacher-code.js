require.config({paths:{vs:'../node_modules/monaco-editor/min/vs'}});
let editor, model, teacher, applying=false, dirty=false, sendTimer=0, remotePath='';
const words=['and','as','assert','async','await','break','class','continue','def','del','elif','else','except','False','finally','for','from','global','if','import','in','is','lambda','None','not','or','pass','raise','return','True','try','while','with','yield','print','input','len','range','enumerate','zip','list','dict','set','tuple','str','int','float','bool','open','super'];
function patch(next){
 const old=model.getValue(); if(old===next)return;
 let start=0; while(start<old.length&&start<next.length&&old[start]===next[start])start++;
 let a=old.length,b=next.length; while(a>start&&b>start&&old[a-1]===next[b-1]){a--;b--;}
 const from=model.getPositionAt(start),to=model.getPositionAt(a),scrollTop=editor.getScrollTop(),scrollLeft=editor.getScrollLeft();
 applying=true; model.pushEditOperations(editor.getSelections(),[{range:new monaco.Range(from.lineNumber,from.column,to.lineNumber,to.column),text:next.slice(start,b),forceMoveMarkers:true}],sels=>sels); applying=false;
 editor.setScrollPosition({scrollTop,scrollLeft});
}
function receive(){
 const path=teacher.remotePath||'', text=teacher.remoteText||'';
 if(path!==remotePath){remotePath=path;dirty=false;patch(text);monaco.editor.setModelLanguage(model,/\.pyw?$/i.test(path)?'python':'plaintext');return;}
 if(text===model.getValue()){dirty=false;return;}
 if(!dirty)patch(text);
}
require(['vs/editor/editor.main'],()=>{
 monaco.editor.defineTheme('educodeTeacher',{base:'vs-dark',inherit:true,rules:[{token:'keyword',foreground:'CF8E6D'},{token:'number',foreground:'2AACB8'},{token:'string',foreground:'6AAB73'},{token:'comment',foreground:'747A80'}],colors:{'editor.background':'#1E1F22','editor.foreground':'#BCBEC4','editor.selectionBackground':'#2E436E','editorCursor.foreground':'#CED0D6','editorSuggestWidget.background':'#2B2D30','editorHoverWidget.background':'#2B2D30'}});
 model=monaco.editor.createModel('','python');
 editor=monaco.editor.create(document.getElementById('editor'),{model,theme:'educodeTeacher',automaticLayout:true,fontFamily:'Cascadia Code, Consolas, monospace',fontSize:14,lineHeight:23,minimap:{enabled:false},scrollBeyondLastLine:false,padding:{top:12,bottom:12},quickSuggestions:{other:true,comments:true,strings:true},wordBasedSuggestions:'currentDocument',suggest:{showWords:true,preview:true},smoothScrolling:true});
 monaco.languages.registerCompletionItemProvider('python',{provideCompletionItems(m,p){const range={startLineNumber:p.lineNumber,endLineNumber:p.lineNumber,startColumn:m.getWordUntilPosition(p).startColumn,endColumn:p.column};return {suggestions:words.map((w,i)=>({label:w,insertText:w,range,sortText:String(i).padStart(3,'0'),kind:w==='print'||w==='len'||w==='range'?monaco.languages.CompletionItemKind.Function:monaco.languages.CompletionItemKind.Keyword,detail:'Python'}))};}});
 model.onDidChangeContent(()=>{if(applying||!teacher||!teacher.remotePath)return;dirty=true;clearTimeout(sendTimer);sendTimer=setTimeout(()=>teacher.editRemote(model.getValue()),100);});
 new QWebChannel(qt.webChannelTransport,c=>{teacher=c.objects.backend.teacher;teacher.remoteChanged.connect(receive);teacher.remoteEditRejected.connect(()=>{dirty=false;receive();});receive();});
});
