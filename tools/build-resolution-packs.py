"""Bake 2400p and 1200p archives on the exact 600p texture grid."""
import argparse
from collections import defaultdict
from contextlib import ExitStack
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import tempfile
from zipfile import ZipFile, ZipInfo

from PIL import Image

HEIGHT = "compiled/render-height.txt"
LOOKUP = "images/pool_caustic_effect.jpg"
LIMIT = 2048


def atlas_regions(manifest):
    pages = defaultdict(dict)
    for table in ("definition_atlases", "scene_atlases"):
        for definition in manifest[table].values():
            for layout in [definition, *definition.get("variants", [])]:
                for image in layout["images"]:
                    region = tuple(image["region"][:4])
                    pages[layout["atlas_path"]].setdefault(region, image["files"][0])
    if set(pages) != set(manifest["static_definitions"]["atlases"]):
        raise ValueError("Incomplete atlas layout manifest")
    return pages


def font_pages(art, manifest, archive):
    """Place HD glyph pixels at the compiler's shared logical coordinates."""
    fonts = json.loads(art.resolve("fonts.json").read_bytes())
    masks = {Path(n).stem[1:]: n for n in archive.namelist() if n.startswith("data/_")}
    pages = {}
    for font in fonts["fonts"]:
        layers = manifest["font_layouts"][font["font"]]
        for layer in font["layers"]:
            layout = layers[str(layer["id"])]
            name = layout["image"]
            mask = name.startswith("data/")
            if mask:
                name = masks[Path(name).stem]
            if name in pages:
                continue  # BrianneTod32 and Plain share the same main layer.
            with Image.open(BytesIO(archive.read(name))) as base:
                page = Image.new("L" if mask else "RGBA", (base.width * 4, base.height * 4))
            with Image.open(art.resolve(layer["image"].removeprefix("high-resolution/"))) as source:
                if list(source.size) != [4 * v for v in layer["logicalSize"]]:
                    raise ValueError(f"Invalid HD font page: {name}")
                pixels = source.getchannel("A") if mask else source.convert("RGBA")
                for ch, (x, y, w, h) in layout["rects"].items():
                    left, top, width, height = layer["glyphRects"][ch]
                    if (w, h) != (width, height):
                        raise ValueError(f"Font geometry changed: {name}, glyph {ch}")
                    if w and h:
                        tile = pixels.crop((4*left, 4*top, 4*(left+w), 4*(top+h)))
                        page.paste(tile, (4*x, 4*y))
            pages[name] = page
    return pages


class Artwork:
    def __init__(self, library):
        config = json.loads((library / "library.json").read_bytes())
        layers = config["editions"]["pvz_perf-hd"]["layers"]
        self.roots = [library / name / "high-resolution" for name in reversed(layers)]
        self.bindings = json.loads(self.resolve("images.json").read_bytes())["images"]
        self.crops = json.loads(self.resolve("../definitions/ui/source-crops.json").read_bytes())["images"]
        self.logical_crops = json.loads((Path(__file__).resolve().parents[1] /
                                        "assets/definitions/ui/source-crops.json").read_bytes())["images"]
        self.packed = json.loads((Path(__file__).resolve().parents[1] /
                                    'config/assets/definitions/packed-masters.json').read_bytes())
        self.masters = library / 'variants/pvz_perf/source-art/packed-masters/4x'
        self.paired = self.masters.parent.parent / 'paired-masters/4x'
        self.headers = {}

    def resolve(self, name):
        for directory in self.roots:
            source = directory / name
            if source.is_file():
                return source
        raise FileNotFoundError(name)

    def binding(self, key):
        aliases = {"images/background3_baked.jpg": "images/background3.jpg",
                   "images/background4_baked.jpg": "images/background4.jpg",
                   "images/zombiefinalnote.png": "images/zombiefinalnoteblack.png"}
        key = aliases.get(key, key)
        return self.bindings.get(key) or self.bindings.get(key.rsplit(".", 1)[0])

    def canvas(self, path):
        with Image.open(self.resolve(path)) as source:
            image = source.convert("RGBA")
        crop = self.crops.get("high-resolution/" + path)
        if crop and list(image.size) != crop["canvas"]:
            left, top, right, bottom = crop["bounds"]
            if image.size != (right - left, bottom - top):
                raise ValueError(f"Invalid 4x crop for {path}")
            canvas = Image.new("RGBA", crop["canvas"])
            canvas.paste(image, (left, top))
            return canvas
        return image

    def image(self, key, original, *, atlas=False):
        size = (original.width * 4, original.height * 4)
        if key.startswith("images/unified/"):
            folder = "cards" if Path(key).name.startswith("special_") else "images"
            image = self.canvas(f"current/{folder}/{Path(key).name}")
            if image.size != size:
                raise ValueError(f"Invalid unified texture dimensions: {key}")
            return image
        if key in self.headers:
            # Shared empty pixels are emitted separately by CompactUi.
            if original.getchannel("A").getbbox() is None:
                return Image.new("RGBA", size)
            name, x, y = self.headers[key]
            image = self.canvas(f"current/images/almanac_{name}header.png")
            page = Image.new("RGBA", size)
            if x < 0 or y < 0 or x * 4 + image.width > size[0] or y * 4 + image.height > size[1]:
                raise ValueError(f"HD title exceeds shared bounds: {key}")
            page.paste(image, (x * 4, y * 4))
            return page
        if key.startswith("images/button_down_"):
            key = key.replace("button_down_", "button_")
        if key == "images/acheesements_back_highlight.png":
            # HD origin (110,40), original origin (128,55).
            return self.canvas("current/images/acheesements_back_highlight.png").crop(
                (72, 60, 72 + size[0], 60 + size[1]))
        paired = self.paired / key
        if paired.is_file():
            with Image.open(paired) as master:
                if master.size != size:
                    raise ValueError(f'Atlas region disagrees with paired masters: {key}')
                image = master.convert('RGBA')
            if key == 'reanim/selectorscreen_bg_right.png':
                shadows = (('survival', (1344, 545)), ('challenge', (1360, 876)),
                           ('zengarden', (1364, 1156)))
                for name, position in shadows:
                    shadow = self.canvas(f'current/reanim/selectorscreen_shadow_{name}.png')
                    image.alpha_composite(shadow, position)
            return image
        path = self.binding(key)
        if key.startswith("images/almanac/"):
            path = "current/images/almanac_" + Path(key).name
        if path:
            if key.lower() in self.packed:
                source = self.masters / key.lower()
                with Image.open(source if source.exists() else self.resolve(path)) as master:
                    if master.size != size:
                        w, h, x, y, tw, th = self.packed[key.lower()]
                        if atlas and master.size == (4 * w, 4 * h) and original.size == (tw, th):
                            # Retain the full filter footprint until both resolutions are ready.
                            return master.convert("RGBA")
                        if size == (4 * w, 4 * h) and master.size == (4 * tw, 4 * th):
                            canvas = Image.new("RGBA", size)
                            canvas.paste(master, (4 * x, 4 * y))
                            return canvas
                        raise ValueError(f"Incorrect packed master dimensions: {key}")
                    return master.convert("RGBA")
            image = self.canvas(path)
            if key == "particles/rain.png":
                image.putalpha(image.getchannel("A").point(lambda a: (a * 64 + 127) // 255))
            logical = self.logical_crops.get("runtime/" + key)
            if logical and image.size != size:
                image = image.crop(tuple(v * 4 for v in logical["bounds"]))
            if key.startswith("images/acheesements_") and image.size == (5600, 900):
                margin = (image.width - size[0]) // 2
                left, _, right, _ = image.getbbox()
                if min(left, image.width - right) < margin:
                    raise ValueError(f"4x strip exceeds the shared crop: {key}")
                image = image.crop((margin, 0, image.width - margin, image.height))
            if image.size == size:
                return image
            raise ValueError(f"4x size mismatch for {key}: {path} gave {image.size}, expected {size}")
        raise ValueError(f"Missing 4x source for {key}")


def downsample_1200p(image):
    return image.resize((image.width // 2, image.height // 2), Image.Resampling.BICUBIC)


def bake_page(art, original, regions):
    full = Image.new("RGBA", (original.width * 4, original.height * 4))
    half = Image.new("RGBA", (original.width * 2, original.height * 2))
    for (x, y, width, height), key in regions.items():
        base = original.crop((x, y, x + width, y + height))
        tile = art.image(key, base, atlas=True)
        small = downsample_1200p(tile)
        if tile.size != (width * 4, height * 4):
            _, _, left, top, _, _ = art.packed[key.lower()]
            bounds = (left, top, left + width, top + height)
            tile = tile.crop(tuple(v * 4 for v in bounds))
            small = small.crop(tuple(v * 2 for v in bounds))
        if base.getbbox() and not tile.getbbox():
            raise ValueError(f"Visible 1x frame has an empty 4x master: {key}")
        if key == "reanim/rain_circle.png" or key.startswith("reanim/rain_splash"):
            for impact in (tile, small):
                impact.putalpha(impact.getchannel("A").point(lambda a: (a * 100 + 127) // 255))
        full.paste(tile, (x * 4, y * 4))
        half.paste(small, (x * 2, y * 2))
    return full, half


def encode(image, suffix):
    stream = BytesIO()
    if suffix in (".jpg", ".jpeg"):
        image.convert("RGB").save(stream, "JPEG", quality=95, subsampling=0)
    elif suffix == ".gif":
        image.save(stream, "GIF", optimize=False)
    else:
        image.save(stream, "PNG", compress_level=1)
    return stream.getvalue()


def bake(cache, library, output):
    manifest = json.loads((cache / "manifest.json").read_bytes())
    pages = atlas_regions(manifest)
    art = Artwork(library)
    almanac = manifest["scene_atlases"]["compiled/scene/almanac.compiled"]
    titles = {row["name"]: row["trim_rect"] for row in almanac["sprites"]}
    for name, x, y in (("index", 100, 15), ("plant", 59, 12), ("zombie", 32, 20)):
        left, top, _, _ = titles[f"ALMANAC_{name.upper()}BACK"]
        art.headers[f"images/almanac_{name}back.png"] = (name, x-left, y-top)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        with ExitStack() as stack:
            base = stack.enter_context(ZipFile(cache / "main.pak64"))
            if base.read(HEIGHT).strip() != b"600":
                raise ValueError("Expected a 600p master")
            fonts = font_pages(art, manifest, base)
            archives = {scale: stack.enter_context(ZipFile(Path(temp) / str(scale), "w"))
                        for scale in (4, 2)}
            for name in base.namelist():
                data = base.read(name)
                if sha256(data).hexdigest() != manifest["files"][name]["sha256"]:
                    raise ValueError(f"Package and manifest disagree on {name}")
                suffix = Path(name).suffix
                master = None
                native_jpeg = None
                if suffix in (".png", ".jpg", ".jpeg", ".gif") and name != LOOKUP:
                    with Image.open(BytesIO(data)) as original:
                        if max(original.size) > LIMIT:
                            raise ValueError(f"{name} exceeds the 600p texture limit")
                        if name in fonts:
                            master = fonts.pop(name)
                        elif name in pages:
                            master, half = bake_page(art, original, pages[name])
                        elif suffix in (".jpg", ".jpeg") and Path(art.binding(name) or "").suffix == suffix:
                            # Keep the HD JPEG bitstream intact, including the baked pool backgrounds.
                            native_jpeg = art.resolve(art.binding(name)).read_bytes()
                            with Image.open(BytesIO(native_jpeg)) as source:
                                if source.format != "JPEG" or source.size != (4*original.width, 4*original.height):
                                    raise ValueError(f"Invalid native HD JPEG for {name}")
                                master = source.convert("RGB")
                        else:
                            master = art.image(name, original)
                for scale, archive in archives.items():
                    if name == HEIGHT:
                        data = f"{600 * scale}\n".encode()
                    elif master is not None:
                        if scale == 2:
                            master = half if name in pages else downsample_1200p(master)
                        data = native_jpeg if scale == 4 and native_jpeg else encode(master, suffix)
                    archive.writestr(ZipInfo(name), data)
        for scale in archives:
            folder = output / f"{600 * scale}p"
            folder.mkdir(exist_ok=True)
            (Path(temp) / str(scale)).replace(folder / "main.pak64")
    print(f"{len(pages)} shared layouts, HD sources verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--library", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    bake(args.cache, args.library, args.output)
