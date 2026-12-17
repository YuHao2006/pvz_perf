import createSaveConverter from './save-tool-core.js';
let engine,generator;
onmessage=async({data})=>{
 try{
  if (['generate','extract','validate','dfu'].includes(data.request?.op)) {
   generator ??= import('./save-generate.js').catch(error => {generator=null;throw error});
   const result = await (await generator).runCurrentSaveTool(data);
   if (result) {
    postMessage(result,result.bytes ? [result.bytes.buffer] : []);
    return;
   }
  }
  engine??=Promise.resolve().then(()=>createSaveConverter()).catch(error=>{engine=null;throw Error('存档格式核心初始化失败：'+(error.message||error))});
  const module=await engine;
  for(const dir of ['/input','/output']){
   try{module.FS.mkdir(dir)}catch(error){if(!module.FS.analyzePath(dir).exists)throw error}
   for(const name of module.FS.readdir(dir))if(name!=='.'&&name!=='..')module.FS.unlink(dir+'/'+name);
  }
  module.FS.writeFile('/input/'+data.name,new Uint8Array(data.bytes));
  if(data.request){
   const {op,mode}=data.request;
   if(op==='dfu'){
    const error=module.ccall('pvz_dfu_save','string',['string'],[data.name]);
    if(error)throw Error(error);
    const name=module.ccall('pvz_conversion_output_name','string',[],[]);
    if(name){const bytes=module.FS.readFile('/output/'+name);postMessage({bytes},[bytes.buffer])}
    else postMessage({unchanged:true});
    return;
   }
   if(!['extract','validate','repair-plant-attacks','repair-survival-transition'].includes(op))throw Error('独立存档工具暂不支持此操作：'+op);
   const repair=op==='repair-survival-transition'?2:+(op==='repair-plant-attacks');
   const error=module.ccall('pvz_inspect_save','string',['string','number','number'],[data.name,mode,repair]);
   if(error)throw Error(error);
   const metadata=JSON.parse(module.ccall('pvz_save_metadata','string',[],[]));
   const name=module.ccall('pvz_conversion_output_name','string',[],[]);
   if(name){const bytes=module.FS.readFile('/output/'+name);postMessage({metadata,bytes},[bytes.buffer])}
   else postMessage({metadata});
   return;
  }
  const error=module.ccall('pvz_convert_save','string',['string','number','number','number'],[data.name,data.target,+data.round,+data.user]);
  if(error)throw Error(error);
  const name=module.ccall('pvz_conversion_output_name','string',[],[]);
  const bytes=module.FS.readFile('/output/'+name);
  postMessage({name,bytes},[bytes.buffer]);
 }catch(error){postMessage({error:error.message||String(error)})}
 finally{
  if(engine)try{
   const module=await engine;
   for(const dir of ['/input','/output'])for(const name of module.FS.readdir(dir))if(name!=='.'&&name!=='..')module.FS.unlink(dir+'/'+name);
  }catch{}
 }
};
