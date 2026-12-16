export function createPCMBuffer(context,samples,channels,rate){
 if(!Number.isInteger(channels)||channels<1||channels>2||!Number.isInteger(rate)||rate<=0||!samples.length||samples.length%channels)throw Error('Invalid PCM audio');
 const frames=samples.length/channels,buffer=context.createBuffer(channels,frames,rate);
 for(let channel=0;channel<channels;++channel){const output=buffer.getChannelData(channel);for(let i=0;i<frames;++i)output[i]=samples[i*channels+channel]}
 return buffer;
}
export class SoundEngine {
 constructor(context){this.context=context;this.sources=new Map();this.channels=new Map();this.master=context.createGain();this.master.connect(context.destination)}
 async decode(bytes){
  const header=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  if(bytes.length>=24&&header.getUint32(0)===0x2e736e64){
   const offset=header.getUint32(4),size=header.getUint32(8),encoding=header.getUint32(12),rate=header.getUint32(16),channels=header.getUint32(20);
   if(encoding!==1||!channels||!rate||offset>bytes.length)throw Error('Unsupported AU audio format');
   const count=Math.min(size===0xffffffff?bytes.length-offset:size,bytes.length-offset),frames=Math.floor(count/channels);
   const buffer=this.context.createBuffer(channels,frames,rate);
   for(let channel=0;channel<channels;++channel){const output=buffer.getChannelData(channel);for(let i=0;i<frames;++i){const u=(~bytes[offset+i*channels+channel])&255;const value=((((u&15)<<3)+132)<<((u&112)>>4))-132;output[i]=(u&128?-value:value)/32768}}
   return buffer;
  }
  // Keep WAV support for authored sound packs; shipped OGG never reaches the
  // browser codec path. Pass only this view, not unrelated ArrayBuffer bytes.
  if(bytes.length>=12&&header.getUint32(0)===0x52494646&&header.getUint32(8)===0x57415645)
   return this.context.decodeAudioData(bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength));
  throw Error('Unsupported sound encoding; OGG must be decoded by Wasm');
 }
 loadPCM(id,samples,channels,rate){this.sources.set(id,{buffer:createPCMBuffer(this.context,samples,channels,rate),promise:Promise.resolve()})}
 load(id,bytes){const entry={buffer:null};entry.promise=this.decode(bytes).then(buffer=>{entry.buffer=buffer});entry.promise.catch(()=>{});this.sources.set(id,entry)}
 async finish(){await Promise.all(Array.from(this.sources.values(),s=>s.promise))}
 release(id){this.sources.delete(id)}
 voice(channel){
  let voice=this.channels.get(channel);
  if(voice)return voice;
  const gain=this.context.createGain(),pan=this.context.createStereoPanner();
  gain.connect(pan);
  pan.connect(this.master);
  voice={channel,gain,pan,source:null,buffer:null,offset:0,started:0,rate:1,
         volume:1,balance:0,playing:false,loop:false};
  voice.ended=event=>{
   const node=event.target;
   node.disconnect();
   if(voice.source!==node)return;
   voice.source=null;
   this.setPlaying(voice,false);
  };
  this.channels.set(channel,voice);
  return voice;
 }
 setPlaying(voice,active){
  if(voice.playing===active)return;
  voice.playing=active;
  this.onPlayingChanged?.(voice.channel,active);
 }
 position(v){const value=v.offset+(v.playing?(this.context.currentTime-v.started)*v.rate:0);return v.loop&&v.buffer?value%v.buffer.duration:value}
 setLevels(v,volume,pan){
  const gain=Math.max(0,volume),balance=Math.max(-1,Math.min(1,pan/10000));
  if(v.volume!==gain){v.gain.gain.value=gain;v.volume=gain}
  if(v.balance!==balance){v.pan.pan.value=balance;v.balance=balance}
 }
 play(id,channel,loop,volume,pitch,pan){
  const buffer=this.sources.get(id)?.buffer;
  if(!buffer)return false;
  const v=this.voice(channel);
  this.detach(v);
  v.buffer=buffer;
  v.loop=loop;
  v.offset=0;
  v.rate=2**(pitch/12);
  this.setLevels(v,volume,pan);
  this.start(v);
  return true;
 }
 start(v){
  const node=this.context.createBufferSource();
  node.buffer=v.buffer;
  node.loop=v.loop;
  if(v.rate!==1)node.playbackRate.value=v.rate;
  node.connect(v.gain);
  node.onended=v.ended;
  v.started=this.context.currentTime;
  node.start(0,v.loop?v.offset%v.buffer.duration:Math.min(v.offset,v.buffer.duration));
  v.source=node;
  this.setPlaying(v,true);
 }
 detach(v){
  if(!v.source)return;
  v.source.onended=null;
  v.source.stop();
  v.source.disconnect();
  v.source=null;
 }
 stop(channel){
  const v=this.channels.get(channel);
  if(!v)return;
  this.detach(v);
  this.setPlaying(v,false);
  v.offset=0;
  v.buffer=null;
 }
 playing(channel){return this.channels.get(channel)?.playing||false}
 pause(channel){
  const v=this.channels.get(channel);
  if(!v)return 0;
  v.offset=this.position(v);
  this.detach(v);
  this.setPlaying(v,false);
  return Math.round(v.offset*1000);
 }
 resume(channel,offset,loop){
  const v=this.channels.get(channel);
  if(!v?.buffer)return;
  this.detach(v);
  v.offset=offset/1000;
  v.loop=loop;
  this.start(v);
 }
 parameters(channel,volume,pitch,pan){
  const v=this.channels.get(channel);
  if(!v)return;
  this.setLevels(v,volume,pan);
  const rate=2**(pitch/12);
  if(rate===v.rate)return;
  v.offset=this.position(v);
  v.started=this.context.currentTime;
  v.rate=rate;
  if(v.source)v.source.playbackRate.value=rate;
 }
 volume(value){this.master.gain.value=Math.max(0,value)}
 close(){for(const channel of this.channels.keys())this.stop(channel);for(const v of this.channels.values()){v.gain.disconnect();v.pan.disconnect()}this.channels.clear();this.sources.clear();this.master.disconnect()}
}
