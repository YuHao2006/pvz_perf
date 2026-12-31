// DAT64 v7. Wire offsets follow SaveRecordMapping.h and PoolRecords.h.
// Each template starts with the production serializer's records at column/row zero.
import catalogGzip from './save-prefab.js';
import {int,uint,float,putInt,putFloat} from './save-model.js';
import {makeRecipe} from './save-lineups.js';

const schema = 0x10759;
const pages = 256;
const zombieSlots = pages * 256, pickupSlots = pages * 512, projectileSlots = pages * 1024;
const gridSlots = 128, clusterSlots = pages * 1024, emitterSlots = pages * 2048;
const particleSlots = pages * 4096;
const animationsPerPage = 1024;
const animationCapacity = pages * animationsPerPage;
const animationEnd = ((pages - 1) << 16) + 4096;
const attachmentEnd = animationCapacity + clusterSlots;
const trackStride = 92;
const tracksPerPage = 4096;
const trackCapacity = 256 * tracksPerPage;
const boardFields = {scene:1516, sun:1536, seed:1780, nextStage:1740};
const plantFields = {type:4, col:32, imitater:52, asleep:69, body:177, blink:181,
    sleep:185, cluster:189, x:193, y:197, row:210, order:214};
const plantStride = 218, gridStride = 119, animationStride = 191, zombieStride = 384;
const decode = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
let catalogPromise;
async function catalog() {
    if (!catalogPromise) {
        const stream = new Blob([decode(catalogGzip)]).stream().pipeThrough(new DecompressionStream('gzip'));
        catalogPromise = new Response(stream).json().catch(error => {
            catalogPromise = undefined;
            throw error;
        });
    }
    return catalogPromise;
}

function word(n) {
    const bytes = new Uint8Array(4);
    putInt(bytes, 0, n);
    return bytes;
}
function join(parts) {
    const bytes = new Uint8Array(parts.reduce((n, part) => n + part.length, 0));
    let offset = 0;
    for (const part of parts) {
        bytes.set(part, offset);
        offset += part.length;
    }
    return bytes;
}
function block(bytes) {
    return [word(bytes.length), bytes];
}
function requireSave(condition) {
    if (!condition) throw Error('DAT64 v7 存档数据不完整或布局不匹配');
}
export function isV7(bytes) {
    return bytes?.length >= 48 && uint(bytes,8) === 7 && uint(bytes,36) === schema && uint(bytes,40) === 0;
}

class Pool {
    constructor(header, data, limit = 65535) {
        this.key = header.length === 12 ? uint(header,0) : null;
        this.used = uint(header,header.length-8);
        this.live = uint(header,header.length-4);
        requireSave(this.live <= this.used && this.used <= limit &&
            (this.key === null || (this.key > 0 && this.key <= 65535)));
        this.data = data;
        this.added = [];
    }
    append(record, capacity = 1) {
        const slot = Math.ceil(this.used / capacity) * capacity;
        const id = this.key === null ? slot : this.key * 65536 + slot;
        if (this.key !== null) this.key = this.key % 65535 + 1;
        this.used = slot + capacity;
        this.live += capacity;
        putInt(record,0,id);
        this.added.push(record);
        return id;
    }
    write(tail = new Uint8Array()) {
        return [...(this.key === null ? [] : [word(this.key)]),word(this.used),word(this.live),...block(join([this.data,...this.added,tail]))];
    }
}

// The high bit of the capacity byte adds one shared float after the v7 cluster header.
const runHeaderBytes = 25, emitterBytes = 100;
function firstEmitter(bytes, at) {
    requireSave(at + runHeaderBytes <= bytes.length);
    const flags = bytes[at+4], capacity = flags & 0x7f, count = bytes[at+5];
    requireSave(capacity > 0 && capacity <= 64 && !(capacity & (capacity-1)) && count <= capacity);
    at += runHeaderBytes;
    if (flags & 0x80) {
        requireSave(count > 0 && at + 4 <= bytes.length);
        const scale = float(bytes, at);
        requireSave(Number.isFinite(scale) && scale > 0);
        at += 4;
    }
    return at;
}
function emitterEnd(bytes) {
    let end = 0, at = 0, total = 0;
    while (at < bytes.length) {
        const start = firstEmitter(bytes,at);
        const first = uint(bytes,at), count = bytes[at+5];
        requireSave(first >= end && first < clusterSlots);
        end = first + 1;
        at = start;
        for (let i=0; i<count; ++i) {
            requireSave(at + emitterBytes <= bytes.length);
            if (bytes[at+96] !== 1) ++total;
            const particles = bytes[at+98] | (bytes[at+99]<<8);
            at += emitterBytes + 4*particles;
        }
    }
    requireSave(at === bytes.length);
    return {end,total};
}

function readSave(bytes) {
    requireSave(isV7(bytes) && new TextDecoder().decode(bytes.subarray(0,8)) === 'PVZDAT64' &&
        uint(bytes,12) === 48 && uint(bytes,16) === 1073 && uint(bytes,20) === 3 &&
        uint(bytes,24) === bytes.length - 48 && uint(bytes,28) === 0);
    let at = 0;
    function take(n) {
        requireSave(at + n <= bytes.length);
        at += n;
        return bytes.subarray(at-n,at);
    }
    const readBlock = () => take(uint(take(4),0));
    const pool = limit => new Pool(take(12),readBlock(),limit);
    const slotPool = limit => new Pool(take(8),readBlock(),limit);
    const header = take(48), board = readBlock(), waves = readBlock();
    const zombies = pool(zombieSlots), magnets = readBlock(), plants = pool(256), gifts = slotPool();
    const projectiles = slotPool(projectileSlots), pickups = pool(pickupSlots), mowers = slotPool();
    const grid = slotPool(gridSlots), particles = slotPool(particleSlots);
    const emitters = readBlock(), animations = slotPool(animationEnd), attachments = slotPool(attachmentEnd);
    requireSave(board.length === 2244 && magnets.length%5 === 0);
    // Only independent animations have a slot in the trailing scene list.
    const recordsEnd = animationStride*animations.live;
    const sceneSlots = animations.data.subarray(recordsEnd);
    animations.data = animations.data.subarray(0,recordsEnd);
    requireSave(animations.data.length === recordsEnd && animations.live <= animationCapacity + 256 + zombieSlots + pickupSlots &&
        sceneSlots.length%4 === 0 && sceneSlots.length <= animations.live*4);
    let record = 0;
    let previous = -1;
    for (let i=0; i<sceneSlots.length; i+=4) {
        const slot = uint(sceneSlots,i);
        while (record<recordsEnd && uint(animations.data,record)<slot) record += animationStride;
        requireSave(slot>previous && slot<animations.used && record<recordsEnd &&
            uint(animations.data,record)===slot);
        previous = slot;
    }
    for (const [p,stride] of [[zombies,zombieStride],[plants,plantStride],[grid,gridStride]]) {
        requireSave(p.data.length === 2*(p.used-p.live) + stride*p.live);
    }
    const trackStart = at;
    // Boss records precede the per-animation track streams.
    for (let i=0; i<zombies.live; i++) {
        const offset = 2*(zombies.used-zombies.live) + i*zombieStride;
        if (int(zombies.data,offset+4) === 25) requireSave(readBlock().length === 65);
    }
    let nextTrack = 0;
    const occupied = new Set();
    for (let i=0; i<animations.live; i++) {
        take(4);
        const tags = readBlock(), records = readBlock();
        let live = 0;
        requireSave(tags.length <= 64);
        for (let j=0; j<tags.length; ++j) {
            requireSave(tags[j] <= (j === 0 ? 3 : 1));
            live += tags[j] & 1;
        }
        requireSave(records.length === live * trackStride);
        for (let offset=0; offset<records.length; offset+=trackStride) {
            const slot = uint(records,offset);
            const page = slot >>> 16, local = slot & 65535;
            requireSave(page < 256 && local < tracksPerPage && !occupied.has(slot));
            occupied.add(slot);
            nextTrack = Math.max(nextTrack, page * tracksPerPage + local + 1);
        }
    }
    const tracks = [bytes.subarray(trackStart,at)];
    const fixed = Array.from({length:6},readBlock);
    const end = take(12);
    requireSave(at === bytes.length && uint(end,0) === 8 && uint(end,4) === 0xbba5a9af && uint(end,8) === 0xb4a9abbe);
    return {header,board,waves,zombies,magnets,plants,gifts,projectiles,pickups,mowers,grid,
        particles,emitters,emitterEnd:emitterEnd(emitters),animations,sceneSlots,attachments,tracks,nextTrack,fixed,end};
}

function writeSave(doc) {
    const bytes = join([doc.header,...block(doc.board),...block(doc.waves),...doc.zombies.write(),
        ...block(doc.magnets),...doc.plants.write(),...doc.gifts.write(),...doc.projectiles.write(),
        ...doc.pickups.write(),...doc.mowers.write(),...doc.grid.write(),...doc.particles.write(),
        ...block(doc.emitters),...doc.animations.write(doc.sceneSlots),...doc.attachments.write(),
        ...doc.tracks,...doc.fixed.flatMap(block),doc.end]);
    putInt(bytes,24,bytes.length-48);
    return bytes;
}

function shift(bytes,offset,delta) {
    putFloat(bytes,offset,float(bytes,offset)+delta);
}
function relink(bytes,offset,ids,invalid=0xffffffff) {
    const old = uint(bytes,offset);
    if (old === invalid) return;
    requireSave(ids.has(old));
    putInt(bytes,offset,ids.get(old));
}

function appendAnimations(doc, animations, attachments, tracks, order, movingID, dx, dy) {
    const animationIDs = new Map(), attachmentIDs = new Map();
    for (let at=0; at<animations.length; at+=animationStride) {
        const record = animations.subarray(at,at+animationStride);
        const old = uint(record,0);
        if (old === movingID) {
            shift(record,104,dx);
            shift(record,116,dy);
        }
        putInt(record,180,int(record,180)+order);
        if ((doc.animations.used & 65535) >= animationsPerPage)
            doc.animations.used = ((doc.animations.used >>> 16) + 1) << 16;
        animationIDs.set(old,doc.animations.append(record));
    }
    // Initial plant attachments contain only reanimation children.
    for (let at=0; at<attachments.length;) {
        const tag = attachments[at+4], count = tag & 31;
        const size = 5+41*count;
        const record = attachments.subarray(at,at+size);
        for (let i=0; i<count; i++) {
            requireSave((record[9+i*41]&63) === 2);
            relink(record,5+i*41,animationIDs);
        }
        attachmentIDs.set(uint(record,0),doc.attachments.append(record,1<<((tag>>5)&3)));
        at += size;
    }
    // Each prefab starts at slot zero. Give every inserted state its own
    // encoded page and local slot, then fix the saved attachment head.
    for (let at=0; at<tracks.length;) {
        const payload = at + 12 + uint(tracks,at + 4);
        const size = uint(tracks,payload - 4);
        at = payload + size;
        requireSave(size % trackStride === 0 && at <= tracks.length);
        for (let i=payload; i<at; i+=trackStride) {
            requireSave(doc.nextTrack < trackCapacity);
            const slot = doc.nextTrack++;
            putInt(tracks,i,(Math.floor(slot / tracksPerPage) << 16) | (slot % tracksPerPage));
            relink(tracks,i + 4,attachmentIDs);
        }
    }
    doc.tracks.push(tracks);
    return animationIDs;
}

// A Plantern owns one cluster with two emitters. Keep their global definition
// numbers and regenerate the child IDs in the destination particle pool.
function appendLight(doc,particles,cluster,dx,dy,order) {
    const ids = new Map();
    for (let at=0; at<particles.length; at+=80) {
        const particle = particles.subarray(at,at+80);
        shift(particle,48,dx);
        shift(particle,52,dy);
        ids.set(uint(particle,0),doc.particles.append(particle));
    }
    const id = doc.emitterEnd.end;
    requireSave(id < clusterSlots && doc.emitterEnd.total + 2 <= emitterSlots && (cluster[4] & 0x7f) === 2 && cluster[5] === 2);
    putInt(cluster,0,id);
    putInt(cluster,18,int(cluster,18)+order);
    for (let at=firstEmitter(cluster,0); at<cluster.length;) {
        shift(cluster,at+56,dx);
        shift(cluster,at+60,dy);
        const count = cluster[at+98] | cluster[at+99]<<8;
        at += emitterBytes;
        for (let j=0; j<count; j++,at+=4) relink(cluster,at,ids,0xffffffff);
    }
    ++doc.emitterEnd.end;
    doc.emitterEnd.total += 2;
    doc.emitters = join([doc.emitters,cluster]);
    return id;
}

function gridY(scene,x,y) {
    if (scene >= 4) return 70+85*y+Math.max(0,5-x)*20;
    return 80+(scene===2 || scene===3 ? 85 : 100)*y;
}

const nocturnal = new Set([8,9,10,12,13,14,15,24,31,42]);
const heads = new Set([0,5,7,18,28,40]);
function placeLineup(data,doc,{scene,cells,rake}) {
    let magnetSlot = doc.magnets.length/5; // initial magnets have no flying items
    const pots = new Map();
    function add(at,type,imitated,asleep=false) {
        const kind = asleep && nocturnal.has(type) ? type+48 : type;
        const [record,animations,attachments,tracks,particles,cluster] = data[scene+':'+kind].map(decode);
        const col = at%9, row = Math.floor(at/9);
        const grid = type>=96;
        const dx = 80*(col-(grid ? int(record,68) : 0));
        const dy = gridY(scene,col,row)-gridY(scene,grid ? int(record,68) : 0,grid ? int(record,72) : 0);
        const order = grid ? 0 : row*10000-dx;
        const ids = appendAnimations(doc,animations,attachments,tracks,order,
            uint(record,grid ? 92 : plantFields.sleep),dx,dy);
        if (grid) {
            putInt(record,68,col);
            putInt(record,72,row);
            if (type===98) {
                shift(record,76,dx);
                shift(record,80,dy);
                relink(record,92,ids);
            }
            doc.grid.append(record);
            return;
        }
        const f = plantFields;
        putInt(record,f.col,col);
        putInt(record,f.row,row);
        putInt(record,f.imitater,imitated ? 48 : -1);
        shift(record,f.x,dx);
        shift(record,f.y,dy);
        putInt(record,f.order,int(record,f.order)+order);
        for (const offset of [f.body,f.blink,f.sleep]) relink(record,offset,ids);
        if (type===4) relink(record,8,ids);
        if (heads.has(type)) for (const offset of [8,12,16]) relink(record,offset,ids);
        if (type===31) {
            const id = magnetSlot++;
            putInt(record,8,id);
            doc.magnets = join([doc.magnets,word(id),new Uint8Array(1)]);
        }
        if (cluster.length) putInt(record,f.cluster,appendLight(doc,particles,cluster,dx,dy,order));
        if (type===33) pots.set(at,animations);
        else if (type!==30 && type!==35 && pots.has(at)) {
            // A supporting pot stops its idle motion after planting.
            putFloat(pots.get(at),72,0);
        }
        doc.plants.append(record);
    }
    cells.forEach((cell,at) => {
        const base = (cell>>6)&3;
        if (base===1 || base===2) add(at,base===1 ? 16 : 33,cell&32);
    });
    cells.forEach((cell,at) => {
        const type = (cell>>10)-1;
        if (type===47 && at%9===8) throw Error('玉米加农炮需要两列空间');
        if (type>=0) add(at,type,cell&512,!(cell&256));
    });
    cells.forEach((cell,at) => {
        if (cell&16) add(at,30,cell&8);
        if (cell&4) add(at,35,cell&2);
        if (((cell>>6)&3)===3) add(at,97);
        if (cell&1) add(at,96);
    });
    if (rake) add(7+(rake-1)*9,98);
    if (doc.plants.used>256 || doc.grid.used>gridSlots || doc.particles.used>particleSlots || magnetSlot>128 ||
        doc.animations.used>animationEnd || doc.attachments.used>attachmentEnd) throw Error('布阵超出游戏对象池容量');
}

function configureMusic(music,tune) {
    const orders = [0,0,0x30,0x5e,0x7d,0xb8,0x7a];
    const tempos = [0,115,120,71,183,80,100];
    const speeds = [0,3,3,2,5,2,3];
    putInt(music,16,tune);
    putInt(music,20,1);
    putInt(music,24,tune<=5 ? 2 : -1);
    putInt(music,28,tune!==2 && tune<=5 ? 3 : -1);
    putFloat(music,36,tempos[tune]);
    putFloat(music,40,speeds[tune]);
    putInt(music,72,orders[tune]);
    putInt(music,76,tune===2 ? 0x5c : orders[tune]);
    music[80] = 1;
    music[81] = 0;
}

export async function generateV7(request,profile) {
    const mode = request.mode ?? 58;
    if (!Number.isInteger(mode) || mode<0 || mode>72 || [34,35,71].includes(mode))
        throw Error('此模式没有关卡存档');
    if (profile.length<894 || new TextDecoder().decode(profile.subarray(0,8))!=='PVZUSR64' || int(profile,8)!==13)
        throw Error('用户明细无效');
    const r = request.recipe;
    if (!Array.isArray(r?.cells) || r.cells.length!==54 || !Number.isInteger(r.rake) || r.rake<0 ||
        Array.from(r.cells).some(c=>!Number.isInteger(c) || c<0 || (c>>>10)>48 || c>65535))
        throw Error('布阵数据无效');
    const recipe = makeRecipe(r,r.flags,r.seed,r.scene,r.sun);
    const data = await catalog();
    const endless = mode>=56 && mode<=60;
    const scene = readSave(decode(data['scene'+recipe.scene]));
    const level = mode===0 ? int(profile,12) : 1;
    const finished = mode!==0 || int(profile,20)!==0 ? 1 : 0;
    const base = data[[mode,level,finished].join(':')];
    if (!endless && !base) throw Error('缺少此关卡的初始记录');
    const doc = endless ? scene : readSave(decode(base));
    if (!endless) {
        doc.board.set(scene.board.subarray(4,220),4);
        doc.board.set(scene.board.subarray(1144,1168),1144);
        putInt(doc.board,boardFields.scene,recipe.scene);
    } else {
        putInt(doc.fixed[4],124,recipe.flags/2-1);
    }
    doc.board.fill(0,1132,1144); // fog offset and clearing deadline
    putInt(doc.board,boardFields.sun,recipe.sun);
    putInt(doc.board,boardFields.seed,recipe.seed);
    configureMusic(doc.fixed[5],endless ? 6 : [1,2,3,4,5,2][recipe.scene]);
    placeLineup(data,doc,recipe);
    const bytes = writeSave(doc);
    return {bytes,metadata:inspectV7(bytes,mode)};
}

export async function runCurrentSaveTool({request,bytes,profile}) {
    if (request.op === 'generate') return generateV7(request,new Uint8Array(profile));
    if (!['validate','extract','dfu'].includes(request.op)) throw Error('当前工具仅支持生成、校验和提取 v7 布阵');
    if (!isV7(bytes)) {
        if (request.op === 'dfu') return {unchanged:true};
        throw Error('仅支持 DAT64 v7 关卡快照');
    }
    const metadata = inspectV7(bytes,request.mode);
    return request.op === 'dfu' ? {unchanged:true} : {metadata};
}

export function inspectV7(bytes,mode=58) {
    const {board,plants,grid,mowers,fixed} = readSave(bytes);
    const cells = Array(54).fill(0);
    let healthyPlants = 0, rake = 0;
    const f = plantFields;
    for (let i=2*(plants.used-plants.live); i<plants.data.length; i+=plantStride) {
        const p = plants.data.subarray(i,i+plantStride);
        if (p[68] || int(p,40)<=0) continue;
        const col = int(p,f.col), row = int(p,f.row), at = row*9+col;
        if (col<0 || col>=9 || row<0 || row>=6) continue;
        healthyPlants++;
        const type = int(p,f.type), im = int(p,f.imitater)===48;
        if (type===16 || type===33) cells[at] |= (type===16 ? 64 : 128) | (im ? 32 : 0);
        else if (type===30) cells[at] |= 16 | (im ? 8 : 0);
        else if (type===35) cells[at] |= 4 | (im ? 2 : 0);
        else if (type>=0 && type<48) cells[at] |= ((type+1)<<10) | (im ? 512 : 0) | (p[f.asleep] ? 0 : 256);
    }
    for (let i=2*(grid.used-grid.live); i<grid.data.length; i+=gridStride) {
        const type = int(grid.data,i+4), row = int(grid.data,i+72), col = int(grid.data,i+68);
        if (row<0 || row>=6 || col<0 || col>=9) continue;
        if (type===11) rake = row+1;
        if (type===3) cells[row*9+col] |= 1;
        if (type===1) cells[row*9+col] |= 192;
    }
    const music = fixed[5];
    const repickPending = int(board,boardFields.nextStage+4)>=0 &&
        (uint(board,boardFields.nextStage)>0 || int(board,boardFields.nextStage+4)>0);
    return {mode,level:int(board,1520),sun:int(board,boardFields.sun),mowers:mowers.live,
        healthyPlants,plants:plants.live,cards:int(fixed[3],48),scene:int(board,boardFields.scene),
        rake,flags:(int(fixed[4],124)+Number(repickPending))*2,repickPending,
        seed:int(board,boardFields.seed),cells,
        music:{tune:int(music,16),order:int(music,72),drumsOrder:int(music,76),
            tempo:float(music,36),speed:float(music,40)}};
}
