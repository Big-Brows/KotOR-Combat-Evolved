"""Prepare the native NPC sandbox catalog from an owned K1 installation.

No deployment or installation writes. Generated UTC/UTI data and reports stay in
ignored platforms/out. Native character data is retained; sandbox clones clear
story callbacks/dialogue and receive collision-free resource names. Local item
templates are copied byte-for-byte under content-derived aliases.
"""
from pathlib import Path
import argparse
import ast
import hashlib
import importlib.util
import json
import re
import struct
import subprocess
import sys

REPO = Path(__file__).resolve().parents[2]
OUT = REPO / 'platforms/out/unnamed-melee-npcs'
NAMES = {
    'Wookiee', 'Wookiee Rebel', 'Wookiee Guard', 'Wookiee Thug',
    'Wookiee Warrior', 'Wookiee Elite Warrior',
    'Gamorrean', 'Gamorrean Elite', 'Gamorrean Chief', 'Gamorrean Raider',
    'Gamorrean Raid Leader', 'Gamorrean Patrol', 'Gamorrean Warrior', 'Vulkar Lab Guard',
    'Aqualish Thug', 'Black Vulkar', 'Black Vulkar Captain', 'Black Vulkar Thug', 'Bouncer', 'Bounty Hunter',
    'Captive Republic Soldier', 'Czerka Guard', 'Czerka Guard Captain',
    'Czerka Liaison Officer', 'Czerka Merchant', 'Czerka Patrol Guard',
    'Czerka Scientist', 'Czerka Thug', 'Dark Jedi', 'Dark Jedi Apprentice',
    'Dark Jedi Master', 'Drunk Man', 'Duros', 'Duros Warrior',
    'Elder Councillor', 'Elder Rakata', 'Elder Researcher', 'Elder Elite Warrior', 'Elder Warrior', 'Elite Warrior',
    'Garage Head', 'Genoharadan Hunter', 'Guard', 'Hidden Bek',
    'Hidden Bek Guard', 'Hidden Bek Lookout', 'Hidden Bek Captain', 'Hidden Bek Thug', 'Holy Warrior', 'Jedi',
    'Jedi Knight', 'Junior Czerka Scientist', 'Lavin Thug', 'Mandalorian',
    'Mandalorian Captain', 'Mandalorian Commander', 'Mandalorian Elite',
    'Mandalorian Warrior', 'Mercenary', 'Miner', 'Mining Team Captain',
    'Rakata', 'Rakatan Elite Warrior', 'Rakatan Warrior', 'Republic Soldier',
    'Rodian', 'Rodian Prisoner', 'Rodian Thug', 'Rodian Crony', 'Sand People Chieftain',
    'Sand People Guard', 'Sand People Warrior', 'Sith Academy Guard',
    'Sith Acolyte', 'Sith Advanced Trooper', 'Sith Assault Trooper', 'Sith Apprentice', 'Sith Captain',
    'Sith Commander', 'Sith Diplomat', 'Sith Duelist', 'Sith Elite Trooper',
    'Sith Elite Warrior', 'Sith Governor', 'Sith Grenadier', 'Sith Guard',
    'Sith Heavy Trooper', 'Sith Interrogator', 'Sith Lieutenant', 'Sith Lord', 'Sith Master',
    'Sith Patrol Leader', 'Sith Security Officer', 'Sith Soldier', 'Sith Student',
    'Sith Teacher', 'Sith Thug', 'Sith Thug Leader', 'Sith Trooper',
    'Spice Lab Tech', 'Tarisian Noble', 'Technician', 'Thug', 'Trandoshan', "Twi'lek Thug",
    'Vulkar Bartender', 'Vulkar Cook', 'Vulkar Enforcer', 'Vulkar Gang Boss',
    'Vulkar Gang Member', 'Vulkar Guard', 'Vulkar Lieutenant',
}
MELEE = {'Stun_Baton', 'Quarter_Staff', 'Ghaffi_Stick', 'Long_Sword',
         'Short_Sword', 'Vibro_Sword', 'Vibro_Blade', 'Double_Bladed_Sword',
         'Vibro_Double_Blade', 'Lightsaber', 'Short_Lightsaber',
         'Double_Bladed_Lightsaber', 'Wookie_Warblade', 'Gammorean_Battleaxe'}
# Installed-data evidence: these variants have equipment records but spawn with
# no native right-hand weapon in this checkout. Exclude them under the user's
# explicit unarmed-NPC exclusion; do not force gear or alter their native feats.
UNARMED_VARIANTS = {
    ('danm14ab_s', 'dan14ab_duros01.utc'),
    ('lev_m40aa_s', 'lev_sithtroop003.utc'),
    ('lev_m40aa_s', 'lev_sithtroop004.utc'),
    ('tar_m10ab_s', 'tar10_vulk10ab2.utc'),
    ('tar_m10ab_s', 'tar10_vulk10ab3.utc'),
    ('tar_m10ab_s', 'tar10_vulkar10ab.utc'),
    ('tar_m10ab_s', 'tar10_vulkguard.utc'),
}


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def main():
    from k1_spawn_menu_catalog import CREATURE_MODELS, DROID_EXCLUSIONS, FACTIONS, HUMANOID_DROID_MODELS, NAMED_NPCS, OTHER_DROID_MODELS, list_ids
    named_sources = {source + '.utc': name for name, entry in NAMED_NPCS.items() for source in entry['sources']}
    assert len(named_sources) == sum(len(entry['sources']) for entry in NAMED_NPCS.values())
    parser = argparse.ArgumentParser(description=__doc__)
    parser.parse_args()
    subprocess.run(['git', '-C', str(REPO), 'check-ignore', '--quiet',
                    str(OUT / 'assets')], check=True)
    OUT.mkdir(parents=True, exist_ok=True)
    assets = OUT / 'assets'
    assets.mkdir(exist_ok=True)
    sys.path.insert(0, str(REPO / 'tools'))
    from gffdump import gff, read_archive
    # Reuse the established typed, section-preserving GFF editor. Load only its
    # class definition; importing the arena builder would regenerate that arena.
    tree = ast.parse((REPO / 'platforms/out/k1-engage-prototype/build-arena.py').read_text())
    cls = next(n for n in tree.body if isinstance(n, ast.ClassDef) and n.name == 'Patch')
    scope = {'struct': struct}
    exec(compile(ast.Module(body=[cls], type_ignores=[]), '<arena-gff-editor>', 'exec'), scope)
    Patch = scope['Patch']
    spec = importlib.util.spec_from_file_location('owned_k1', REPO /
        'platforms/out/k1-engage-prototype/dark-jedi/inspect-owned.py')
    owned = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(owned)
    base = owned.twoda(owned.resource('baseitems', 2017))
    appearances = owned.twoda(owned.resource('appearance', 2017))
    tlk = (owned.game / 'dialog.tlk').read_bytes()
    text_start = struct.unpack_from('<I', tlk, 16)[0]

    def display(value):
        match = re.fullmatch(r'strref (-?\d+) (.*)', str(value))
        if not match:
            return str(value)
        ref = int(match[1])
        if ref < 0:
            return match[2].strip("'")
        off, size = struct.unpack_from('<II', tlk, 20 + 40 * ref + 28)
        return tlk[text_start + off:text_start + off + size].decode('cp1252').strip()

    archives = [(p.stem, read_archive(p)) for p in sorted((owned.game / 'modules').glob('*_s.rim'))]
    archives.append(('global', {n + '.utc': owned.resource(n, t)
                     for n, t in owned.entries if t == 2027}))
    rows, audit, files, named_roster = [], [], set(), []
    for module, archive in archives:
        for resource, raw in sorted(archive.items()):
            if not resource.endswith('.utc'):
                continue
            if (module, resource) in UNARMED_VARIANTS:
                continue
            native = gff(raw)
            named = named_sources.get(f'{module}/{resource}')
            title = named or display(native.get('FirstName', ''))
            appearance = appearances.get(str(native.get('Appearance_Type')), {})
            race = appearance.get('race', '').lower()
            selkath = race in {'n_selkath', 'n_selkathcr'} and title in FACTIONS['Selkath']
            creature = (not named and race in CREATURE_MODELS and
                        not native.get('Plot') and title not in ('', 'Beast', 'Rulan Prolik'))
            droid = (not named and race in HUMANOID_DROID_MODELS | OTHER_DROID_MODELS
                     and bool(title) and title not in DROID_EXCLUSIONS)
            native_droid = droid and (race in OTHER_DROID_MODELS or title in
                {'Disabled Sentry', 'Decomissioned Droid', 'Incomplete Droid', 'Inoperative Droid'})
            if not (named or creature or droid or selkath) and (title not in NAMES or
                    (race.startswith(('c_', 'p_zaalb')) and race != 'c_gammorean')):
                continue
            items, local_items = [], {}
            for slot in native.get('Equip_ItemList', []) + native.get('ItemList', []):
                rr = slot.get('EquippedRes') or slot.get('InventoryRes')
                if not rr:
                    continue
                item_raw = archive.get(rr.lower() + '.uti')
                if item_raw is None:
                    try:
                        item_raw = owned.resource(rr.lower(), 2025)
                    except KeyError:
                        raise RuntimeError(f'Missing item: {module}/{resource}: {rr}')
                item = gff(item_raw)
                label = base.get(str(item.get('BaseItem')), {}).get('label', '')
                items.append({'resource': rr, 'label': label,
                              'weapon': base.get(str(item.get('BaseItem')), {}).get('weaponwield') in ('1','2','3','4','5','6'),
                              'equipped': 'EquippedRes' in slot})
                local_items[rr.lower()] = item_raw
            melee = any(i['label'] in MELEE for i in items)
            if not (named or creature or droid or selkath) and (not melee or not any(i['equipped'] and i['weapon'] for i in items)):
                continue
            alias = 'k1n' + sha((module + '/' + resource).encode())[:12]
            patch = Patch(raw)
            changes = {}
            for field in native:
                if field.startswith('Script') or field == 'Conversation':
                    # Story callbacks may teleport/delete actors or mutate quests.
                    # Use the native generic combat callbacks in this bare arena.
                    value = native[field]
                    keep = value.startswith(('k_def_', 'k_ai_')) if isinstance(value, str) else False
                    if value and not keep:
                        patch.set(field, '')
                        changes[field] = ''
            if 'TemplateResRef' in native:
                patch.set('TemplateResRef', alias)
                changes['TemplateResRef'] = alias
            # Item lists have nested structs. Patch their ResRef field payloads
            # in place, retaining list IDs, slot IDs, properties and every stat.
            replacements = {}
            for rr, item_raw in local_items.items():
                item_alias = 'k1i' + sha(item_raw)[:12]
                target = assets / (item_alias + '.uti')
                target.write_bytes(item_raw)
                files.add(target.name)
                assert target.read_bytes() == item_raw
                replacements[rr] = item_alias
            sherruk = module == 'danm14ac_s' and resource == 'dan14_sherruk.utc'
            saber_pair = ('g_w_lghtsbr01', 'g_w_lghtsbr02')
            for i in range(len(patch.parts[1]) // 12):
                kind, label, offset = struct.unpack_from('<III', patch.parts[1], i * 12)
                if kind != 11 or patch.labels[label] not in ('EquippedRes', 'InventoryRes'):
                    continue
                size = patch.parts[3][offset]
                old = bytes(patch.parts[3][offset + 1:offset + 1 + size]).decode().lower()
                if sherruk and patch.labels[label] == 'InventoryRes' and old in saber_pair:
                    old = 'g_w_vbroswrd04'
                elif sherruk and patch.labels[label] == 'EquippedRes' and old == 'g_w_vbroswrd04':
                    old, *saber_pair = saber_pair
                new = replacements[old].encode()
                struct.pack_into('<I', patch.parts[1], i * 12 + 8, len(patch.parts[3]))
                patch.parts[3] += bytes([len(new)]) + new
            generated = patch.save()
            after = gff(generated)
            expected = json.loads(json.dumps(native))
            expected.update(changes)
            if sherruk:
                saber_pair = ('g_w_lghtsbr01', 'g_w_lghtsbr02')
                weapon_slots = [slot for slot in expected['Equip_ItemList']
                                if slot['EquippedRes'] == 'g_w_vbroswrd04']
                assert len(weapon_slots) == len(saber_pair)
                for slot, saber in zip(weapon_slots, saber_pair):
                    slot['EquippedRes'] = saber
                for slot in expected['ItemList']:
                    if slot['InventoryRes'] in saber_pair:
                        slot['InventoryRes'] = 'g_w_vbroswrd04'
                for item in items:
                    if item['resource'] in (*saber_pair, 'g_w_vbroswrd04'):
                        item['equipped'] = item['resource'] in saber_pair
            for slot in expected.get('Equip_ItemList', []) + expected.get('ItemList', []):
                for field in ('EquippedRes', 'InventoryRes'):
                    if field in slot:
                        slot[field] = replacements[slot[field].lower()]
            assert after == expected, (module, resource, 'Native data changed')
            (assets / (alias + '.utc')).write_bytes(generated)
            files.add(alias + '.utc')
            entry = {'label': title, 'module': module, 'source': resource,
                     'template': alias, 'tag': native.get('Tag'),
                     'appearance': native.get('Appearance_Type'),
                     'body': race, 'appearance_data': appearance, 'items': items,
                     'source_sha256': sha(raw), 'sandbox_fields': changes,
                     'native_data_preserved': not sherruk, 'named': bool(named), 'creature': creature, 'droid': droid, 'native_droid': native_droid,
                     'selkath': selkath, 'status': 'native fallback; Engage body support pending'}
            rows.append(entry)
            audit.append(entry)
            if named and not selkath:
                def weapon_label(item):
                    return item['label'].replace('_', ' ').replace('Wookie ', 'Wookiee ')
                equipped = ['Lightsaber', 'Lightsaber'] if sherruk else [
                    weapon_label(item) for slot, item in zip(list_ids(raw, 'Equip_ItemList'), items)
                    if slot in (16, 32) and item['weapon']]
                carried = [weapon_label(item) for item in items if item['weapon'] and not item['equipped']]
                named_roster.append({'npc': title, 'module': module, 'source': resource,
                    'spawn_resource': alias, 'equipped_weapons': equipped, 'carried_weapons': carried,
                    'appearance_row': entry['appearance'], 'appearance': appearance.get('label', race),
                    'body': race, 'level': sum(c['ClassLevel'] for c in native['ClassList']),
                    'hp': native['MaxHitPoints'], 'force': native.get('ForcePoints', 0),
                    'feat_count': len(native.get('FeatList', []))})
    assert {r['module'] + '/' + r['source'] for r in rows if r['named']} == set(named_sources)
    rows.sort(key=lambda r: (r['label'], r['module'], r['source']))
    from k1_spawn_menu_catalog import metadata, saber_color
    weapon_names = {}
    def weapon_name(item):
        name = display(item.get('LocalizedName', 'Weapon'))
        if item.get('BaseItem') not in (8, 9, 10):
            return name
        model = base[str(item['BaseItem'])]['itemclass'] + '_%03d' % item.get('ModelVariation', 1)
        if model not in weapon_names:
            weapon_names[model] = saber_color(owned.resource(model.lower(), 2002))
        return weapon_names[model] + ' ' + name
    indicators = json.loads(Path(__file__).with_name('k1-spawn-variant-names.json').read_text())
    assert all(re.fullmatch('[0-9a-f]{16}', k) and isinstance(v, str) and v.strip() for k, v in indicators.items())
    metadata(rows, assets, gff, weapon_name, indicators)
    lines = ['2DA V2.0', '', 'label module source template appearance faction variant indicator model look typeorder named nativedroid']
    for i, row in enumerate(rows):
        menu = row['menu']
        quoted = lambda value: '"' + str(value).replace('"', "'") + '"'
        lines.append(f'{i} "{row["label"]}" {row["module"]} {row["source"][:-4]} {row["template"]} {row["appearance"]} ' + ' '.join(quoted(menu[k]) for k in ('faction', 'variant', 'indicator', 'appearance', 'appearance_key', 'type_order')) + f' {int(row["named"])} {int(row["native_droid"])}')
    (assets / 'k1npcs.2da').write_text('\n'.join(lines) + '\n', encoding='ascii')
    files.add('k1npcs.2da')
    manifest = {'native_data_pass': True, 'templates': len(rows),
                'groups': len({r['label'] for r in rows}),
                'files': {n: sha((assets / n).read_bytes()) for n in sorted(files)},
                'coverage': audit, 'scope': 'Unnamed armed humanoids, selected named campaign NPCs, killable creatures and droids',
                'excluded_runtime_unarmed': [f'{module}/{rr}' for module, rr in sorted(UNARMED_VARIANTS)],
                'limitations': 'No game integration verification. Story callbacks cleared; native generic callbacks retained. No stats/powers/feats/equipment edits.'}
    (OUT / 'catalog-report.json').write_text(json.dumps(manifest, indent=2))
    browsing = {}
    for row in rows:
        menu = row['menu']
        identity = (menu['faction'], row['label'], menu['variant'])
        group = browsing.setdefault(identity, {'faction': menu['faction'], 'npc': row['label'],
            'variant_key': menu['variant'], 'appearances': {}, 'sources': []})
        group['sources'].append(f'{row["module"]}/{row["source"]}')
        group['appearances'].setdefault(menu['appearance_key'], {
            'indicator': menu['indicator'], 'appearance': menu['appearance'],
            'body': row['body'], 'template': row['template'],
            'source': f'{row["module"]}/{row["source"]}'})
    groups = list(browsing.values())
    for group in groups:
        group['appearances'] = list(group['appearances'].values())
    (OUT / 'menu-report.json').write_text(json.dumps({'variants': len(groups),
        'appearances': sum(len(g['appearances']) for g in groups), 'groups': groups}, indent=2))
    print(f'NATIVE_NPC_CATALOG_PASS templates={len(rows)} groups={manifest["groups"]} assets={len(files)}')
    if (OUT / 'spawn-menu-roster.json').exists():
        roster_path = OUT / 'spawn-menu-roster.json'
        roster = [r for r in json.loads(roster_path.read_text()) if r['npc'] not in NAMED_NPCS]
        roster_path.write_text(json.dumps(roster + named_roster, indent=2))
        subprocess.run([sys.executable, str(Path(__file__).with_name('prepare-k1-weapon-menu.py'))], check=True)


if __name__ == '__main__':
    main()
