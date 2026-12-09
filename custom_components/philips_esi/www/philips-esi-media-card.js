class PhilipsEsiMediaCard extends HTMLElement {
 setConfig(config) {
  if (!config.entity) throw new Error("entity required");
  this.config=config;
  if (!this.shadowRoot) this.attachShadow({mode:"open"});
  this.shadowRoot.innerHTML=`<style>
  ha-card{padding:16px}.heading{font-size:18px;font-weight:600;margin-bottom:12px}
  select{width:100%;padding:12px;border:1px solid var(--divider-color);border-radius:8px;background:var(--card-background-color);color:var(--primary-text-color);font:inherit}
  .keys{display:grid;grid-template-columns:repeat(7,minmax(0,1fr));gap:4px;margin-top:12px}
  button{border:0;border-radius:8px;background:transparent;color:var(--primary-text-color);min-height:44px;cursor:pointer;padding:4px;display:flex;align-items:center;justify-content:center;flex-direction:column;gap:4px}
  button:hover{background:var(--secondary-background-color)}button:disabled{opacity:.3;cursor:default}
  ha-icon{--mdc-icon-size:24px}.label{font-size:10px}.volume{display:flex;justify-content:center;gap:18px;border-top:1px solid var(--divider-color);margin-top:12px;padding-top:8px}
  .status{font-size:12px;color:var(--secondary-text-color);min-height:16px;margin-top:8px}
  @media(max-width:360px){.keys{grid-template-columns:repeat(4,minmax(0,1fr))}}
  </style><ha-card><div class="heading"></div><select aria-label="Source"></select><div class="keys"></div><div class="volume"></div><div class="status" role="status"></div></ha-card>`;
  this.shadowRoot.querySelector("select").onchange=e=>this.call("media_player","select_source",{source:e.target.value});
  const keys=[["skip-previous","Previous","media_previous_track"],["rewind","REW","rew"],["play-pause","Play/Pause","playpause"],["fast-forward","FF","ff"],["skip-next","Next","media_next_track"],["stop","Stop","media_stop"],["eject","Eject","eject"]];
  for(const [icon,label,action] of keys) this.addButton(".keys",icon,label,action);
  for(const [icon,label,action] of [["volume-minus","Volume −","volume_down"],["volume-mute","Mute","mute"],["volume-plus","Volume +","volume_up"]])this.addButton(".volume",icon,label,action);
  this.refresh();
 }
 addButton(parent,icon,label,action){
  const b=document.createElement("button");b.title=label;b.setAttribute("aria-label",label);b.dataset.action=action;
  const i=document.createElement("ha-icon");i.setAttribute("icon","mdi:"+icon);b.append(i);
  const t=document.createElement("span");t.className="label";t.textContent=label;b.append(t);
  b.onclick=()=>this.press(action);this.shadowRoot.querySelector(parent).append(b);
 }
 set hass(hass){this._hass=hass;this.refresh();}
 refresh(){
  if(!this.config||!this.shadowRoot||!this._hass)return;
  const s=this._hass.states[this.config.entity],a=s?.attributes||{},available=!!s&&!["unavailable","unknown"].includes(s.state);
  this.shadowRoot.querySelector(".heading").textContent=this.config.name||a.friendly_name||"Philips ESI";
  const sel=this.shadowRoot.querySelector("select"),sources=a.source_list||[];
  if(JSON.stringify(this.sources)!==JSON.stringify(sources)){this.sources=sources;sel.replaceChildren(new Option("Select source",""),...sources.map(v=>new Option(v,v)));}
  sel.value=a.source||"";sel.disabled=!available;
  for(const b of this.shadowRoot.querySelectorAll("button")){const act=b.dataset.action;b.disabled=!available||(b.parentElement.className==="keys"&&(!a.transport_available||(act==="eject"&&!a.eject_available)));}
  this.shadowRoot.querySelector(".status").textContent=available?(a.source||"Source unknown")+" · Playback status not verified":"Unavailable";
 }
 async call(domain,service,data={}){
  try{await this._hass.callService(domain,service,{entity_id:this.config.entity,...data});return true;}catch(e){this.shadowRoot.querySelector(".status").textContent=String(e.message||e);return false;}
 }
 async press(action){
  if(["rew","ff","eject","mute"].includes(action))return this.call("media_player","philips_esi_transport",{command:action});
  if(action==="playpause"){const source=this._hass.states[this.config.entity]?.attributes.source;const pause=this.lastSource===source&&this.lastPlay===true; if(await this.call("media_player",pause?"media_pause":"media_play")){this.lastSource=source;this.lastPlay=!pause;}return;}
  if(await this.call("media_player",action)&&action==="media_stop")this.lastPlay=false;
 }
 static getStubConfig(hass){const entity=Object.keys(hass.states).find(k=>k.startsWith("media_player.")&&hass.states[k].attributes.playback_status_verified===false&&"transport_available" in hass.states[k].attributes);return {entity:entity||""};}
 getCardSize(){return 3;}
}
if(!customElements.get("philips-esi-media-card"))customElements.define("philips-esi-media-card",PhilipsEsiMediaCard);
window.customCards=window.customCards||[];if(!window.customCards.some(c=>c.type==="philips-esi-media-card"))window.customCards.push({type:"philips-esi-media-card",name:"Philips ESI Media Card",description:"Source and physical transport controls"});
