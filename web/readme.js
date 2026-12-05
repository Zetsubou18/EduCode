'use strict';
// One renderer for project Markdown and package READMEs.
const readmeParser=window.markdownit({html:true,linkify:true,typographer:false,breaks:false});
window.renderReadme=function(source,format='text/markdown'){
 const html=/markdown/i.test(format)?readmeParser.render(source||''):
  /html/i.test(format)?source||'':'<pre>'+String(source||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;')+'</pre>';
 return DOMPurify.sanitize(html,{USE_PROFILES:{html:true},FORBID_TAGS:['style','form','input','button'],FORBID_ATTR:['style','srcset']});
};
