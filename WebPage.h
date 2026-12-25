#pragma once
constexpr char webPage[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>adv_calc</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:var(--bar);color:var(--ink);font:16px ui-monospace,monospace}
main{max-width:700px;min-height:100svh;margin:auto;background:var(--paper);padding:clamp(14px,4vw,32px);display:flex;flex-direction:column;gap:12px}
header{display:flex;align-items:center;justify-content:space-between;padding-bottom:14px;border-bottom:1px solid var(--line)}
strong{font-size:21px;letter-spacing:-1px}
small,#history{color:var(--muted)}
#history,#preview,output{display:block;white-space:nowrap;overflow-x:auto;overflow-y:hidden;flex-shrink:0;padding-block:6px}
#history{min-height:22px;font-size:14px}
#preview{font:clamp(25px,6vw,38px) ui-monospace,monospace;min-height:58px;padding:10px 0}
input{font:18px monospace;color:inherit;width:100%;background:transparent;padding:9px 0;border:none;border-bottom:1px solid var(--line);caret-color:var(--accent)}
input:focus{outline:none;border-color:var(--accent)}
output{text-align:right;font-size:clamp(24px,6vw,36px);color:var(--accent);min-height:50px}
section{display:grid;grid-template-columns:repeat(5,1fr);gap:7px;flex:1}
button{border:0;border-radius:10px;color:inherit;background:var(--bar);font:600 clamp(15px,4vw,21px) monospace;min-height:44px;touch-action:manipulation}
button:active{transform:scale(.94)}
.op{color:var(--accent)}
.run{color:var(--paper);background:var(--accent)}
article,aside{display:flex;flex-direction:column;gap:10px;min-width:0}
aside{flex:1}
nav{display:flex;gap:5px}
nav button{font:600 14px monospace;flex:1;color:var(--muted);background:transparent;min-height:36px;border-radius:0;border-bottom:2px solid var(--line)}
nav button[aria-pressed=true]{color:var(--accent);border-color:currentColor}
math,mi,mn,mo{font-family:ui-monospace,monospace;font-style:normal;math-auto-transform:none}
mi{text-transform:none}
@media(orientation:landscape){
  main{max-width:1250px;display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.1fr);grid-template-rows:auto 1fr;column-gap:4vw;padding:clamp(10px,3vh,32px)}
  header{grid-column:1/-1}
  article{justify-content:center}
  aside{justify-content:center}
  section{flex:none;grid-auto-rows:clamp(36px,10vh,78px)}
  button{min-height:0;font-size:clamp(13px,2.4vw,21px)}
}
@media(orientation:landscape) and (max-height:480px){
  main,aside,article{gap:5px}
  header{padding-bottom:4px}
  nav button{min-height:28px}
  section{gap:4px;grid-auto-rows:max(29px,calc((100svh - 110px)/6))}
}
@media(max-width:380px){button{padding:0;font-size:14px}section{gap:4px}}
</style>
<main>
<header><strong>adv_calc</strong><small id="status">@mode@</small></header>
<article>
<div id="history"></div>
<div id="preview"></div>
<form><input aria-label="Expression" placeholder="Enter an expression" maxlength="128" autocomplete="off" autocapitalize="off" spellcheck="false" enterkeyhint="go"></form>
<output aria-live="polite"></output>
</article>
<aside>
<nav aria-label="Keyboard"></nav>
<section></section>
</aside>
</main>
<script>
const colors='@colors@'.match(/#[a-f0-9]{6}/g)
;['paper','bar','ink','muted','line','accent'].forEach((k,i)=>document.body.style.setProperty('--'+k,colors[i]))
const find=s=>document.querySelector(s)
const field=find('input'), result=find('output'), preview=find('#preview')
let ans='', previous='', busy=false
function math(tag,...children){
  const node=document.createElementNS('http://www.w3.org/1998/Math/MathML',tag)
  if(tag==='mi')node.setAttribute('mathvariant','normal')
  node.append(...children)
  return node
}
function render(){
  result.textContent=''
  const tokens=field.value.match(/[A-Za-z]+|\d*\.?\d+|[^\s]/g)||[]
  let pos=0
  function atom(){
    const t=tokens[pos++]
    if(t==='('){
      const inside=sequence()
      const closed=tokens[pos]===')'
      if(closed)pos++
      return math('mrow',math('mo','('),inside,math('mo',closed?')':''))
    }
    if(t==='Sqrt' && tokens[pos]==='('){
      const group=atom()
      if(group.lastElementChild.textContent===')')return math('msqrt',group.children[1])
      return math('mrow',math('mi','Sqrt'),group)
    }
    return math(/[a-z]/i.test(t)?'mi':/\d/.test(t)?'mn':'mo',t==='*'?'×':t)
  }
  function power(){
    let base=atom()
    if(tokens[pos]==='^' && tokens[pos+1] && tokens[pos+1]!==')'){
      pos++
      base=math('msup',base,power())
    }
    return base
  }
  function sequence(){
    const row=math('mrow')
    while(pos<tokens.length && tokens[pos]!==')'){
      let part=power()
      while(tokens[pos]==='/' && tokens[pos+1] && tokens[pos+1]!==')'){
        pos++
        part=math('mfrac',part,power())
      }
      row.append(part)
    }
    return row
  }
  const tree=math('math',sequence())
  tree.setAttribute('display','inline')
  preview.replaceChildren(pos===tokens.length?tree:field.value)
  preview.scrollLeft=preview.scrollWidth
}
field.oninput=render
function edit(key){
  let a=field.selectionStart,b=field.selectionEnd
  const selected=field.value.slice(a,b)
  if(key==='AC'){field.value='';render();return}
  if(key===')' && a===b && field.value[a]===')'){
    const next=a+(field.value.startsWith(')/(',a)?3:1)
    field.setSelectionRange(next,next)
    return
  }
  if(key==='⌫'){
    if(a===b)a=Math.max(0,a-1)
    key=''
  }
  const wrap=key.endsWith('()')
  if(wrap)key=key.slice(0,-1)+selected+')'
  if(field.value.length+key.length-b+a>128)return
  field.setRangeText(key,a,b,'end')
  if(wrap)field.setSelectionRange(a+key.length-1,a+key.length-1)
  render()
}
async function solve(){
  const q=field.value.trim()
  if(!q||busy)return
  busy=true
  try{
    const response=await fetch('/solve',{method:'POST',body:new URLSearchParams({q,ans})})
    const text=await response.text()
    if(q!==field.value.trim())return
    const fraction=text.match(/^= (-?\d+)\/(\d+) (= .+)$/)
    if(fraction){
      const [,numerator,denominator,decimal]=fraction
      const ratio=math('mfrac',math('mn',numerator),math('mn',denominator))
      result.replaceChildren('= ',math('math',ratio),' '+decimal)
      result.style.fontSize=Math.max(15,Math.min(36,result.clientWidth / ((decimal.length+4+Math.max(numerator.length,denominator.length))*0.63)))+'px'
    }else{
      result.style.fontSize=''
      result.textContent=text
    }
    if(response.ok && !/^(Error|Number too large)/.test(text)){
      ans=response.headers.get('X-Answer')||ans
      find('#history').textContent=previous
      previous=q+'  '+text
    }
  }catch{result.textContent='Host offline'}
  finally{busy=false}
}
find('form').onsubmit=e=>{e.preventDefault();solve()}
const pages={
  Basic:['√','a/b','x','^','π','7','8','9','÷','(','4','5','6','×',')','1','2','3','−',',','0','.','=','+','Ans'],
  Functions:['Sin','Cos','Tan','Rad','π','Sqrt','Log','Ln','Abs','E','Floor','Ceil','Round','Gcd','Lcm','(',')',',','x','Ans','^','!','%','a/b','=']
}
const insert={'√':'Sqrt()','π':'Pi','÷':'/','×':'*','−':'-'}
function press(label){
  if(label==='OK'){solve();return}
  if(label==='←'||label==='→'){
    const a=field.selectionStart,b=field.selectionEnd
    const next=label==='←'?Math.max(0,a-(a===b)):Math.min(field.value.length,b+(a===b))
    field.setSelectionRange(next,next)
    field.inputMode='none'
    field.focus({preventScroll:true})
    return
  }
  if(label==='a/b'){
    const start=field.selectionStart
    const numerator=field.value.slice(start,field.selectionEnd)
    if(field.value.length+5>128)return
    field.setRangeText('('+numerator+')/()',start,field.selectionEnd)
    const cursor=start+(numerator?numerator.length+4:1)
    field.setSelectionRange(cursor,cursor)
    render()
  }else if(/^[A-Z][a-z]+$/.test(label)&&label!=='Ans'){
    edit(label+'()')
    showPage('Basic')
  }else edit(insert[label]||label)
}
field.onpointerdown=()=>field.inputMode='text'
function makeButton(label,action){
  const button=document.createElement('button')
  button.textContent=label
  button.onmousedown=e=>e.preventDefault()
  button.onclick=action
  return button
}
function showPage(name){
  for(const tab of find('nav').children)tab.setAttribute('aria-pressed',tab.textContent===name)
  const keys=[...pages[name],'←','→','⌫','AC','OK']
  find('section').replaceChildren(...keys.map(label=>{
    const button=makeButton(label,()=>press(label))
    button.className=label==='OK'?'run':/^\d$/.test(label)?'':'op'
    return button
  }))
}
for(const name of Object.keys(pages))find('nav').append(makeButton(name,()=>showPage(name)))
showPage('Basic')
setInterval(async()=>{
  try{
    const r=await fetch('/ping',{signal:AbortSignal.timeout(4000)})
    find('#status').textContent=r.ok?'@mode@':'Offline'
  }catch{find('#status').textContent='Offline'}
},6000)
</script></html>)HTML";
