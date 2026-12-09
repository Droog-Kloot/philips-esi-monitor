class PhilipsEsiVolume extends HTMLElement {
 setConfig(c){if(!c.topic)throw Error('topic required');this.topic=c.topic;this.render();}
 set hass(h){this._hass=h;}
 send(payload){this._hass?.callService('mqtt','publish',{topic:this.topic+'/command',payload,retain:false,qos:0});}
 stop(){if(this.timer){clearInterval(this.timer);this.timer=null;this.send('hold_stop');}}
 disconnectedCallback(){this.stop();window.removeEventListener('blur',this.blur);}
 render(){this.stop();this.innerHTML='<ha-card><div style="display:flex;justify-content:center;gap:12px;padding:16px"><button aria-label="Volume down" style="touch-action:none;padding:14px">🔉 −</button><button aria-label="Mute toggle" style="padding:14px">Mute</button><button aria-label="Volume up" style="touch-action:none;padding:14px">🔊 +</button></div></ha-card>';let [down,mute,up]=this.querySelectorAll('button');mute.onclick=()=>this.send('mute_a');for(let [b,p] of [[down,'hold_down'],[up,'hold_up']]){b.onpointerdown=e=>{e.preventDefault();this.stop();b.setPointerCapture(e.pointerId);this.send(p);this.timer=setInterval(()=>this.send(p),400);};for(let ev of ['pointerup','pointercancel','lostpointercapture'])b.addEventListener(ev,()=>this.stop());b.onclick=e=>{if(e.detail===0)this.send(p==='hold_up'?'volup_a':'voldown_a');};}this.blur=()=>this.stop();window.addEventListener('blur',this.blur);}
 getCardSize(){return 1;}
}
customElements.define('philips-esi-volume',PhilipsEsiVolume);
