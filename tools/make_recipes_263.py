#!/usr/bin/env python3
"""Generate the "Bloques 26.3" recipes from the real Minecraft 26.3 data.

Usage:
  python tools/make_recipes_263.py <26.3 recipe dir> <26.3 item tags dir>

  <recipe dir>  = data/minecraft/recipe of the 26.3 client.jar
  <tags dir>    = data/minecraft/tags/item of the same jar

Writes src/net/minecraft/src/NewFeatureRecipes263.inc (included by
NewFeatures::addRecipes) and tools/recipes_263_report.txt.

Why generated (user 06-12-2026): the hand-written list missed most recipes
(crimson stem -> planks did not exist) and had invented ones. Every recipe here
is a 26.3 crafting_shaped / crafting_shapeless / smelting recipe whose result
is one of our NewFeatures blocks/items, or a 1.5.2 wooden basic (sticks,
crafting table, chest...) made from our new planks/logs. Nothing is invented:
an ingredient with no 1.5.2 or NewFeatures equivalent drops the recipe and it
is listed in the report. Stonecutting, smithing and blasting have no 1.5.2
station and are only listed.

Known simplification: a tag ingredient ("#minecraft:planks") is expanded into
one recipe per member, so all slots of that key must hold the same wood (Java
lets you mix them).
"""
import collections
import glob
import itertools
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src', 'net', 'minecraft', 'src')
OUT = os.path.join(SRC, 'NewFeatureRecipes263.inc')
REPORT = os.path.join(HERE, 'recipes_263_report.txt')

# 26.3 vanilla id -> (1.5.2 C++ expression, damage). damage -1 = any.
COLORS = ['white', 'orange', 'magenta', 'light_blue', 'yellow', 'lime', 'pink', 'gray',
          'light_gray', 'cyan', 'purple', 'blue', 'brown', 'green', 'red', 'black']
VANILLA = {
    'stick': ('Item::stick', 0), 'glass': ('Block::glass', 0), 'wheat': ('Item::wheat', 0),
    'nether_wart': ('Item::netherStalkSeeds', 0), 'gold_ingot': ('Item::ingotGold', 0),
    'iron_ingot': ('Item::ingotIron', 0), 'coal': ('Item::coal', 0), 'charcoal': ('Item::coal', 1),
    # 1.5.2 has no separate white dye: bone meal is the white dye.
    'bone_meal': ('Item::dyePowder', 15), 'bone': ('Item::bone', 0),
    'blaze_rod': ('Item::blazeRod', 0), 'clay': ('Block::blockClay', 0), 'clay_ball': ('Item::clay', 0),
    'cobblestone': ('Block::cobblestone', 0), 'stone': ('Block::stone', 0),
    'mossy_cobblestone': ('Block::cobblestoneMossy', 0), 'stone_bricks': ('Block::stoneBrick', 0),
    'mossy_stone_bricks': ('Block::stoneBrick', 1), 'cracked_stone_bricks': ('Block::stoneBrick', 2),
    'chiseled_stone_bricks': ('Block::stoneBrick', 3),
    'sandstone': ('Block::sandStone', 0), 'chiseled_sandstone': ('Block::sandStone', 1),
    'cut_sandstone': ('Block::sandStone', 2),
    'nether_bricks': ('Block::netherBrick', 0), 'nether_brick': ('Item::netherrackBrick', 0),
    'dirt': ('Block::dirt', 0), 'gravel': ('Block::gravel', 0), 'sand': ('Block::sand', 0),
    'glowstone': ('Block::glowStone', 0), 'glowstone_dust': ('Item::lightStoneDust', 0),
    'end_stone': ('Block::whiteStone', 0), 'redstone': ('Item::redstone', 0),
    'quartz': ('Item::netherQuartz', 0), 'quartz_block': ('Block::blockNetherQuartz', 0),
    'chiseled_quartz_block': ('Block::blockNetherQuartz', 1), 'quartz_pillar': ('Block::blockNetherQuartz', 2),
    'emerald': ('Item::emerald', 0), 'magma_cream': ('Item::magmaCream', 0),
    'torch': ('Block::torchWood', 0), 'vine': ('Block::vine', 0), 'string': ('Item::silk', 0),
    'iron_nugget_vanilla': None,
    'gold_nugget': ('Item::goldNugget', 0), 'diamond': ('Item::diamond', 0),
    'lapis_lazuli': ('Item::dyePowder', 4), 'cocoa_beans': ('Item::dyePowder', 3),
    'ink_sac': ('Item::dyePowder', 0), 'slime_ball': ('Item::slimeBall', 0),
    'gunpowder': ('Item::gunpowder', 0), 'paper': ('Item::paper', 0), 'book': ('Item::book', 0),
    'leather': ('Item::leather', 0), 'feather': ('Item::feather', 0), 'flint': ('Item::flint', 0),
    'snowball': ('Item::snowball', 0), 'ice': ('Block::ice', 0), 'obsidian': ('Block::obsidian', 0),
    'netherrack': ('Block::netherrack', 0), 'soul_sand': ('Block::slowSand', 0),
    'brick': ('Item::brick', 0), 'bricks': ('Block::brick', 0), 'sugar_cane': ('Item::reed', 0),
    'ender_pearl': ('Item::enderPearl', 0), 'chest': ('Block::chest', 0),
    'redstone_torch': ('Block::torchRedstoneActive', 0), 'iron_block': ('Block::blockSteel', 0),
    'gold_block': ('Block::blockGold', 0), 'diamond_block': ('Block::blockDiamond', 0),
    'emerald_block_vanilla': None, 'lapis_block': ('Block::blockLapis', 0),
    'redstone_block': ('Block::blockRedstone', 0), 'pumpkin': ('Block::pumpkin', 0),
    'melon': ('Block::melon', 0), 'netherite_ingot_vanilla': None,
    'sandstone_slab': ('Block::stoneSingleSlab', 1), 'cobblestone_slab': ('Block::stoneSingleSlab', 3),
    'brick_slab': ('Block::stoneSingleSlab', 4), 'stone_brick_slab': ('Block::stoneSingleSlab', 5),
    'smooth_stone_slab': ('Block::stoneSingleSlab', 0), 'quartz_slab_vanilla': None,
    'iron_axe': ('Item::axeSteel', 0), 'iron_pickaxe': ('Item::pickaxeSteel', 0),
    'iron_shovel': ('Item::shovelSteel', 0), 'iron_hoe': ('Item::hoeSteel', 0),
    'iron_sword': ('Item::swordSteel', 0), 'iron_helmet': ('Item::helmetSteel', 0),
    'iron_chestplate': ('Item::plateSteel', 0), 'iron_leggings': ('Item::legsSteel', 0),
    'iron_boots': ('Item::bootsSteel', 0), 'chainmail_helmet': ('Item::helmetChain', 0),
    'chainmail_chestplate': ('Item::plateChain', 0), 'chainmail_leggings': ('Item::legsChain', 0),
    'chainmail_boots': ('Item::bootsChain', 0),
    'oak_log': ('Block::wood', 0), 'spruce_log': ('Block::wood', 1), 'birch_log': ('Block::wood', 2),
    'jungle_log': ('Block::wood', 3),
    'oak_planks': ('Block::planks', 0), 'spruce_planks': ('Block::planks', 1),
    'birch_planks': ('Block::planks', 2), 'jungle_planks': ('Block::planks', 3),
    'oak_slab': ('Block::woodSingleSlab', 0), 'spruce_slab': ('Block::woodSingleSlab', 1),
    'birch_slab': ('Block::woodSingleSlab', 2), 'jungle_slab': ('Block::woodSingleSlab', 3),
}
VANILLA = {k: v for k, v in VANILLA.items() if v is not None}
for i, c in enumerate(COLORS):
    VANILLA[c + '_wool'] = ('Block::cloth', i)
    VANILLA[c + '_dye'] = ('Item::dyePowder', 15 - i)
# white_dye -> bone meal (1.5.2), already 15 above via the loop.

# 1.5.2 vanilla outputs we add for our new woods (the 1.5.2 recipes only take
# Block::planks / Block::wood).
VANILLA_OUT = {
    'stick': ('Item::stick', 0), 'crafting_table': ('Block::workbench', 0), 'chest': ('Block::chest', 0),
    'wooden_pickaxe': ('Item::pickaxeWood', 0), 'wooden_axe': ('Item::axeWood', 0),
    'wooden_shovel': ('Item::shovelWood', 0), 'wooden_hoe': ('Item::hoeWood', 0),
    'wooden_sword': ('Item::swordWood', 0), 'bowl': ('Item::bowlEmpty', 0),
    'jukebox': ('Block::jukebox', 0), 'note_block': ('Block::musicBlock', 0),
    'bookshelf': ('Block::bookShelf', 0), 'piston': ('Block::pistonBase', 0),
    'tripwire_hook': ('Block::tripWireSource', 0), 'charcoal': ('Item::coal', 1),
}


def load_ours():
    data = open(os.path.join(SRC, 'NewFeaturesData.h'), encoding='utf-8').read()
    kinds = {}
    for m in re.finditer(r'^\s*\{(-?\d+), (-?\d+), (-?\d+), (-?\d+), (-?\d+),[^"]*"([a-z0-9_]+)", "', data, re.M):
        kinds[m.group(6)] = int(m.group(5))
    items = set(re.findall(r'^\s*\{\d+, \d+, -?\d+, \d+, \d, "([a-z_]+)"\}', data, re.M))
    craft = set(re.findall(r'^\s*\{\d+, \d+, \d+, \d+, "([a-z_]+)", "', data, re.M))
    ours = {}
    for k, kind in kinds.items():
        # Wall signs, double slabs, the vine bodies and bed/sign blocks are
        # not items of their own.
        if kind in (4, 5, 6, 10) or k.endswith('_vines_plant'):
            continue
        ours[k] = k
    for k in items | craft:
        ours[k] = k
    return ours


def our_key(mcid, ours):
    """26.3 id (no namespace) -> our key, or None."""
    if mcid in ours:
        return mcid
    m = re.fullmatch(r'([a-z_]+)_bed', mcid)
    if m and 'bed_' + m.group(1) in ours:
        return 'bed_' + m.group(1)
    m = re.fullmatch(r'([a-z_]+)_sign', mcid)
    if m and 'sign_' + m.group(1) in ours:
        return 'sign_' + m.group(1)
    if mcid == 'iron_chain' and 'chain' in ours:
        return 'chain'
    return None


class Gen:
    def __init__(self, recipe_dir, tag_dir):
        self.ours = load_ours()
        self.tag_dir = tag_dir
        self.recipes = {}
        for f in sorted(glob.glob(os.path.join(recipe_dir, '*.json'))):
            self.recipes[os.path.basename(f)[:-5]] = json.load(open(f, encoding='utf-8'))
        self.lines = []
        self.dropped = collections.defaultdict(list)  # recipe -> reasons
        self.station = []  # (recipe, type) with no 1.5.2 station
        self.made = collections.Counter()
        self.missing_ing = collections.Counter()

    def tag(self, name):
        name = name.replace('minecraft:', '')
        p = os.path.join(self.tag_dir, name + '.json')
        if not os.path.exists(p):
            return []
        out = []
        for v in json.load(open(p, encoding='utf-8'))['values']:
            v = v if isinstance(v, str) else v['id']
            if v.startswith('#'):
                out += self.tag(v[1:])
            else:
                out.append(v.replace('minecraft:', ''))
        return out

    def ingredient(self, value):
        """26.3 ingredient -> list of (kind, payload) alternatives:
        ('ours', key) or ('van', (expr, dmg)). Missing members are dropped;
        empty list = no equivalent."""
        if isinstance(value, list):
            ids = []
            for v in value:
                ids += self.ingredient_ids(v)
        else:
            ids = self.ingredient_ids(value)
        alts = []
        for i in ids:
            k = our_key(i, self.ours)
            if k is not None:
                alts.append(('ours', k))
            # Some 26.3 blocks exist twice here (our copy and the 1.5.2 one,
            # e.g. quartz_block): both are accepted.
            if i in VANILLA:
                alts.append(('van', VANILLA[i]))
            if k is None and i not in VANILLA:
                self.missing_ing[i] += 1
        # Same 1.5.2 block with every variant -> one wildcard entry.
        van = [a for a in alts if a[0] == 'van']
        exprs = collections.Counter(a[1][0] for a in van)
        if exprs.get('Block::planks', 0) == 4:
            alts = [a for a in alts if not (a[0] == 'van' and a[1][0] == 'Block::planks')] + [('van', ('Block::planks', -1))]
        if exprs.get('Block::wood', 0) == 4:
            alts = [a for a in alts if not (a[0] == 'van' and a[1][0] == 'Block::wood')] + [('van', ('Block::wood', -1))]
        seen = []
        for a in alts:
            if a not in seen:
                seen.append(a)
        return seen, ids

    def ingredient_ids(self, v):
        if isinstance(v, dict):
            v = v.get('item') or ('#' + v['tag'])
        v = v.replace('minecraft:', '')
        if v.startswith('#'):
            return self.tag(v[1:])
        return [v]

    @staticmethod
    def cpp(alt):
        if alt[0] == 'ours':
            return 'nfIn("%s")' % alt[1]
        expr, dmg = alt[1]
        return 'nfVan(%s, %d)' % (expr, dmg)

    def emit(self, name, out_cpp, kind, body_fn, combos):
        for combo in combos:
            self.lines.append('    // %s' % name)
            self.lines.append('    %s;' % body_fn(out_cpp, combo))
            self.made[name] += 1

    def run(self):
        for name, j in self.recipes.items():
            t = j.get('type', '').replace('minecraft:', '')
            r = j.get('result')
            rid = r if isinstance(r, str) else (r.get('id') if isinstance(r, dict) else None)
            if rid is None:
                continue
            rid = rid.replace('minecraft:', '')
            count = r.get('count', 1) if isinstance(r, dict) else 1
            ok = our_key(rid, self.ours)
            vanilla_out = ok is None and rid in VANILLA_OUT
            if ok is None and not vanilla_out:
                continue
            if t not in ('crafting_shaped', 'crafting_shapeless', 'smelting'):
                if ok is not None:
                    self.station.append((name, t))
                continue
            if ok is not None:
                out_cpp = 'nfOut("%s", %d)' % (ok, count)
            else:
                expr, dmg = VANILLA_OUT[rid]
                out_cpp = 'nfVanOut(%s, %d, %d)' % (expr, count, dmg)

            if t == 'smelting':
                alts, ids = self.ingredient(j['ingredient'])
                if vanilla_out:
                    alts = [a for a in alts if a[0] == 'ours']
                if not alts:
                    if ok is not None:
                        self.dropped[name].append('sin equivalente: ' + ','.join(ids))
                    continue
                xp = float(j.get('experience', 0.0))
                for a in alts:
                    self.lines.append('    // %s' % name)
                    self.lines.append('    nfSmelt(%s, %s, %sf);' % (self.cpp(a), out_cpp, repr(xp)))
                    self.made[name] += 1
                continue

            if t == 'crafting_shapeless':
                slots = []
                bad = []
                for ing in j['ingredients']:
                    alts, ids = self.ingredient(ing)
                    if not alts:
                        bad.append(','.join(ids))
                    slots.append(alts)
                if bad:
                    if ok is not None:
                        self.dropped[name].append('sin equivalente: ' + '; '.join(bad))
                    continue
                combos = list(itertools.product(*slots))
            else:
                keymap = {}
                bad = []
                for ch, ing in j['key'].items():
                    alts, ids = self.ingredient(ing)
                    if not alts:
                        bad.append('%s=%s' % (ch, ','.join(ids)))
                    keymap[ch] = alts
                if bad:
                    if ok is not None:
                        self.dropped[name].append('sin equivalente: ' + '; '.join(bad))
                    continue
                chars = sorted(keymap)
                combos = [dict(zip(chars, c)) for c in itertools.product(*(keymap[c] for c in chars))]
            if vanilla_out:
                # The 1.5.2 recipe already covers the all-vanilla case.
                def has_ours(c):
                    vals = c.values() if isinstance(c, dict) else c
                    return any(a[0] == 'ours' for a in vals)
                combos = [c for c in combos if has_ours(c)]
            if len(combos) > 64:
                self.dropped[name].append('demasiadas combinaciones (%d)' % len(combos))
                continue
            for c in combos:
                self.lines.append('    // %s' % name)
                if t == 'crafting_shapeless':
                    args = ', '.join(self.cpp(a) for a in c)
                    self.lines.append('    nfShapeless(manager, %s, { %s });' % (out_cpp, args))
                else:
                    rows = ', '.join('"%s"' % row for row in j['pattern'])
                    keys = ', '.join("'%s', %s" % (ch, self.cpp(c[ch])) for ch in sorted(c))
                    self.lines.append('    nfShaped(manager, %s, { %s, %s });' % (out_cpp, rows, keys))
                self.made[name] += 1

    def write(self):
        head = [
            '// Generated by tools/make_recipes_263.py from the Minecraft 26.3 recipes. Do not edit.',
            '// Included inside NewFeatures::addRecipes (see the helpers nfOut/nfIn/nfVan there).',
        ]
        open(OUT, 'w', encoding='utf-8', newline='\n').write('\n'.join(head + self.lines) + '\n')
        with open(REPORT, 'w', encoding='utf-8', newline='\n') as f:
            f.write('Recetas 26.3 generadas: %d (de %d recetas 26.3)\n\n' % (sum(self.made.values()), len(self.made)))
            have = set()
            for name in self.made:
                j = self.recipes[name]
                r = j['result']
                have.add((r if isinstance(r, str) else r['id']).replace('minecraft:', ''))
            f.write('== Sin receta posible (ingrediente sin equivalente en 1.5.2 ni en Bloques 26.3) ==\n')
            for name, why in sorted(self.dropped.items()):
                f.write('%s: %s\n' % (name, ' | '.join(why)))
            f.write('\n== Solo con estacion que 1.5.2 no tiene (cortapiedras, herreria, alto horno) ==\n')
            for name, t in sorted(self.station):
                f.write('%s (%s)\n' % (name, t))
            f.write('\n== Objetos nuestros sin ninguna receta crafteable tras generar ==\n')
            for k in sorted(self.ours):
                ids = [k]
                if k.startswith('bed_'):
                    ids.append(k[4:] + '_bed')
                if k.startswith('sign_'):
                    ids.append(k[5:] + '_sign')
                if k == 'chain':
                    ids.append('iron_chain')
                if any(i in have for i in ids):
                    continue
                in263 = any(our_key((j['result'] if isinstance(j['result'], str) else j['result'].get('id', '')).replace('minecraft:', ''), self.ours) == k
                            for j in self.recipes.values() if j.get('result'))
                if in263:
                    f.write('%s\n' % k)
            f.write('\n== Ingredientes 26.3 sin equivalente (veces) ==\n')
            for i, n in self.missing_ing.most_common():
                f.write('%s %d\n' % (i, n))


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    g = Gen(sys.argv[1], sys.argv[2])
    g.run()
    g.write()
    print('recetas:', sum(g.made.values()), 'descartadas:', len(g.dropped), 'solo estacion:', len(g.station))


if __name__ == '__main__':
    main()
