import createSaveConverter from './save-tool-core.js';
let converter;

async function importSave({name, bytes, user, target}) {
    if (!/^(?:game\d+_\d+\.dat|user\d+\.dat(?:64)?)$/i.test(name)) {
        throw Error("请使用原版关卡或玩家资料的文件名");
    }
    converter ??= createSaveConverter().catch(error => {
        converter = undefined;
        throw error;
    });
    const runtime = await converter;
    const {FS} = runtime;
    for (const dir of ["/input", "/output"]) {
        if (!FS.analyzePath(dir).exists) FS.mkdir(dir);
    }
    try {
        FS.writeFile("/input/" + name, new Uint8Array(bytes));
        const error = runtime.ccall("pvz_convert_save", "string",
            ["string", "number", "number", "number"], [name, target, 0, Number(user)]);
        if (error) throw Error(error);
        const output = runtime.ccall("pvz_conversion_output_name", "string", [], []);
        return {name: output, bytes: FS.readFile("/output/" + output)};
    } finally {
        for (const dir of ["/input", "/output"]) {
            for (const file of FS.readdir(dir)) {
                if (file !== "." && file !== "..") FS.unlink(dir + "/" + file);
            }
        }
    }
}

self.onmessage = async ({data}) => {
    try {
        let result;
        if (data.request) {
            const {runCurrentSaveTool} = await import("./save-generate.js");
            result = await runCurrentSaveTool(data);
        } else {
            result = await importSave(data);
        }
        self.postMessage(result, result.bytes ? [result.bytes.buffer] : []);
    } catch (error) {
        self.postMessage({error: error.message || String(error)});
    }
};
