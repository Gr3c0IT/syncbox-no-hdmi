// Lingue: i testi delle pagine sono in italiano e fanno da chiave in web/languages/*.json. Vale la scelta fatta
// nella home, altrimenti la lingua del browser, altrimenti l'inglese.
const LANGS=/*LINGUE*/;
const lang=(()=>{
  let l='';try{l=localStorage.getItem('lang')}catch(e){}
  return LANGS[l]?l:(navigator.languages||[navigator.language]).map(x=>x.slice(0,2)).find(x=>LANGS[x])||'en';
})();
const T=(s,...a)=>((LANGS[lang].t||{})[s]||s).replace(/\{(\d)\}/g,(_,i)=>a[i]);
document.documentElement.lang=lang;document.title=T(document.title);
{const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);for(let x;x=w.nextNode();){const s=x.data.trim();if(s&&x.parentNode.tagName!=='SCRIPT')x.data=x.data.replace(s,()=>T(s))}}
for(const a of['aria-label','placeholder'])document.querySelectorAll('['+a+']').forEach(e=>e.setAttribute(a,T(e.getAttribute(a))));
