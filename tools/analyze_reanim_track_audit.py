# -*- coding: utf-8 -*-
"""核对历史转储 reanim_track_audit.tsv 中的轨道引用和重复帧流。

转储时间为 2026-10-02。当前 DSL 已提取动作和根运动，部分挂点也已改名。
只按名字联查，旧表中的枚举值、物理下标和内存占用均属于转储版本。
"""
import io
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TSV = ROOT / 'tools/reanim_track_audit.tsv'


def current_references():
    names = set()
    game = ROOT / 'pvzPerf'
    for path in game.rglob('*'):
        if (path.suffix not in {'.cpp', '.h', '.inl'} or 'generated' in path.parts
                or path.name in {'ReanimTrackId.h', 'ReanimLookup.h'}):
            continue
        code = path.read_text(encoding='utf-8', errors='replace')
        names.update(re.findall(r'\b(?:ReanimTrackId|ReanimTracks::\w+|tracks)::(\w+)', code))

    # 区间下标属于各自的动画定义。先在当前定义中解析出轨道名。
    layers = set()
    units = ROOT / 'assets/definitions/reanim/units'
    if not units.is_dir():
        raise FileNotFoundError('Run tools/select-assets.py to select the current animation definitions')
    for path in units.glob('*.dsl'):
        text = path.read_text(encoding='utf-8')
        tracks = re.findall(r'\bsource-name:\s*"([^"]+)"', text)
        for block in re.findall(r'\bDrawRanges\s*\{([^}]+)\}', text):
            for start, end in re.findall(r'\[(\d+),\s*(\d+)\]', block):
                layers.update(tracks[int(start):int(end)])
        for edit in re.findall(r'\b(?:blank|restore):\s*\[([^]]+)\]', text):
            layers.update(re.findall(r'"([^"]+)"', edit))
    return {s.casefold() for s in names}, {s.casefold() for s in layers}


def main():
    rows = []
    with io.open(TSV, encoding='utf-8') as f:
        header = f.readline()
        for line in f:
            parts = line.rstrip('\n').split('\t')
            if len(parts) != 9:
                continue
            rows.append(dict(
                type=int(parts[0]), typeName=parts[1], idx=int(parts[2]),
                tid=int(parts[3]), idName=parts[4], frames=int(parts[5]),
                visible=int(parts[6]), fontText=int(parts[7]), h=parts[8]))

    direct, authored = current_references()
    for row in rows:
        name = row['idName'].replace('attacher__', 'anchor_', 1).casefold()
        row['referenced'] = name in direct or name in authored

    print('历史转储 %d 轨，%d 种动画，当前代码与 DSL 共引用 %d 个轨道名' % (
        len(rows), len({r['type'] for r in rows}), len(direct | authored)))

    dead = [r for r in rows
            if r['frames'] > 0 and r['visible'] == 0 and r['fontText'] == 0
            and not r['referenced']]
    by_type = defaultdict(list)
    for r in dead:
        by_type[r['typeName']].append(r)
    print('\n== A) 历史全帧不可见且当前未按名引用：%d 轨 / %d 类型 ==' % (len(dead), len(by_type)))
    for name in sorted(by_type, key=lambda n: -len(by_type[n]))[:15]:
        rs = by_type[name]
        print('  %-46s %2d 轨: %s' % (name, len(rs), ', '.join(r['idName'] for r in rs[:6]) + ('...' if len(rs) > 6 else '')))
    if len(by_type) > 15:
        print('  ... 其余 %d 类型' % (len(by_type) - 15))

    # B) 合并候选：同 type 同 streamHash（≥2 轨组）
    groups = defaultdict(list)
    for r in rows:
        groups[(r['type'], r['h'])].append(r)
    dup_groups = {k: v for k, v in groups.items() if len(v) >= 2}
    same_id_groups = {k: v for k, v in dup_groups.items() if len({r['tid'] for r in v}) == 1}
    diff_id_groups = {k: v for k, v in dup_groups.items() if len({r['tid'] for r in v}) > 1}
    n_same = sum(len(v) for v in same_id_groups.values())
    n_diff = sum(len(v) for v in diff_id_groups.values())
    print('\n== B) 合并候选（同 type 内全帧内容逐字节相同）：')
    print('   同 id 重复轨：%d 组 %d 轨' % (len(same_id_groups), n_same))
    for k, v in list(same_id_groups.items())[:8]:
        print('     %-46s id=%s(%s) x%d' % (v[0]['typeName'], v[0]['tid'], v[0]['idName'], len(v)))
    print('   异 id 同内容：%d 组 %d 轨（需逐组核对外观与挂点）' % (len(diff_id_groups), n_diff))
    for k, v in list(diff_id_groups.items())[:10]:
        names = ', '.join('%s(%s)' % (r['idName'], '引用' if r['referenced'] else '未引') for r in v[:4])
        print('     %-42s x%d: %s' % (v[0]['typeName'], len(v), names))

    print('历史转储合计，未按名引用 %d 轨，同 id 重复 %d 轨，异 id 同内容 %d 轨' % (
        len(dead), n_same - len(same_id_groups), n_diff))


if __name__ == '__main__':
    sys.exit(main())
