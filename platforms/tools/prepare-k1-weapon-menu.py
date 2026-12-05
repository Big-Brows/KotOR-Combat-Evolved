"""Deployable browsing table for the approved name/weapon review; no UTC edits."""
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'platforms/out/unnamed-melee-npcs'
subprocess.run(['git', '-C', str(ROOT), 'check-ignore', '--quiet', str(OUT / 'assets/k1npcmenu.2da')], check=True)
spec = importlib.util.spec_from_file_location('review', Path(__file__).with_name('categorize-k1-npc-roster.py'))
review = importlib.util.module_from_spec(spec);spec.loader.exec_module(review)
roster = json.loads((OUT / 'spawn-menu-roster.json').read_text())
coverage = json.loads((OUT / 'catalog-report.json').read_text())['coverage']
assert {r['spawn_resource'] for r in roster} == {r['template'] for r in coverage if not (r.get('creature') or r.get('droid') or r.get('selkath'))}, 'Refresh loaded-stat roster for the current catalog before preparing the menu'
selected = [r for r in roster if r['npc'] != 'Bouncer']
report = review.build('\n'.join('spawn resource: ' + r['spawn_resource'] for r in selected))
lines = ['2DA V2.0', '', 'faction label variant source look']
row = 0
named_templates = {entry['template'] for entry in coverage if entry.get('named')}
next_variant = {}
for group in report['groups']:
    sources = [s for v in group['variants'] for s in v['sources']]
    weapons = ' + '.join(' '.join(w[:1].upper() + w[1:] for w in name.split()) for name in group['equipped_weapons'])
    named = all(s['spawn_resource'] in named_templates for s in sources)
    label = group['foundation'] + (f' ({weapons})' if weapons and not named else '')
    key = (group['faction'], label)
    start = next_variant.get(key, 0)
    for number, variant in enumerate(group['variants'], start):
        source = variant['sources'][0]['spawn_resource']
        for look in group['shared_appearances']:
            appearance = next(s['spawn_resource'] for s in sources if s['appearance_key'] == look['key'])
            lines.append(f'{row} "{group["faction"]}" "{label}" {number} {source} {appearance}')
            row += 1
    next_variant[key] = start + len(group['variants'])
extra_variants = {}
extra_looks = set()
for entry in coverage:
    if not (entry.get('creature') or entry.get('droid') or entry.get('selkath')):
        continue
    label, menu = entry['label'], entry['menu']
    faction = menu["faction"]
    if entry.get('selkath') and not entry.get('named'):
        label += ' (' + menu['indicator'] + ')'
    variants = extra_variants.setdefault((faction, label), {})
    source, number = variants.setdefault(menu['variant'], (entry['template'], len(variants)))
    look = (faction, label, number, menu['appearance_key'])
    if look in extra_looks:
        continue
    extra_looks.add(look)
    lines.append(f'{row} "{faction}" "{label}" {number} {source} {entry["template"]}')
    row += 1
path = OUT / 'assets/k1npcmenu.2da'
path.write_text('\n'.join(lines) + '\n', encoding='ascii')
manifest = OUT / 'catalog-report.json'
catalog = json.loads(manifest.read_text())
catalog['files'][path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
# Obsolete custom overlay is no longer deployed; native alignment effects are used.
catalog['files'].pop('k1npcglow.tga', None)
catalog['weapon_menu'] = {'types': report['npc_type_count'], 'variants': report['stat_variant_count'], 'sources': report['source_count'], 'rows': row}
manifest.write_text(json.dumps(catalog, indent=2))
(OUT / 'weapon-menu-report.json').write_text(json.dumps(report, indent=2))
subprocess.run([__import__('sys').executable, str(Path(__file__).with_name('prepare-k1-npc-combat-policy.py'))], check=True)
print('WEAPON_MENU_PASS', catalog['weapon_menu'])
