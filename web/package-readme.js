'use strict';
new QWebChannel(qt.webChannelTransport,channel=>{
 const host=channel.objects.backend,manager=host.packages,article=document.getElementById('readme');
 let previous='';
 function update(){const detail=manager.details||{},key=JSON.stringify([detail.name,detail.description,detail.descriptionContentType]);if(key===previous)return;previous=key;article.innerHTML=renderReadme(detail.description,detail.descriptionContentType);window.scrollTo(0,0);}
 manager.changed.connect(update);update();
 article.addEventListener('click',event=>{const a=event.target.closest('a');if(!a)return;event.preventDefault();const href=a.getAttribute('href');if(href.startsWith('#')){const target=document.getElementById(href.slice(1));if(target)target.scrollIntoView();}else if(/^https?:/i.test(a.href))host.requestExternalLink(a.href);});
});
