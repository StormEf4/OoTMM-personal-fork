/* Fork: the pages and groups of the Custom tab (CUSTOMIZING.md, "Add a setting") */
import { expect, test } from 'vitest';
import { CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS, DEFAULT_SETTINGS } from '@ootmm/core';

const settings = CUSTOM_SETTINGS as ReadonlyArray<any>;
const pages = new Set(CUSTOM_CATEGORIES.map(c => c.key));
const groups = new Map(CUSTOM_SECTIONS.map(s => [s.key, s]));

/* A group and every group inside it */
const below = (key: string): string[] => [key, ...CUSTOM_SECTIONS.filter(s => s.parent === key).flatMap(s => below(s.key))];

test('Every setting of the Custom tab is on a page or in a group', () => {
  for (const s of settings) {
    if (s.category.startsWith('custom.')) {
      expect(pages.has(s.category) || groups.has(s.category), `${s.key} has the unknown category ${s.category}`).toBe(true);
    }
  }
});

test('Every group leads up to a page, at most one group deep inside another', () => {
  expect(groups.size).toBe(CUSTOM_SECTIONS.length);
  for (const group of CUSTOM_SECTIONS) {
    expect(pages.has(group.key), `${group.key} is also a page`).toBe(false);
    const seen = new Set([group.key]);
    let parent = group.parent;
    while (groups.has(parent)) {
      expect(seen.has(parent), `${group.key} is inside itself`).toBe(false);
      seen.add(parent);
      parent = groups.get(parent)!.parent;
    }
    expect(pages.has(parent), `${group.key} is not on a page`).toBe(true);
    /* The app draws a group of a page as a card and a group inside it under a line, and has no look for a deeper one */
    expect(seen.size, `${group.key} is nested deeper than a group inside a group of a page`).toBeLessThanOrEqual(2);
  }
});

test('The setting a group shows as its title is a toggle of that group, with the same name', () => {
  for (const group of CUSTOM_SECTIONS) {
    if (!group.toggle)
      continue;
    const toggle = settings.find(s => s.key === group.toggle);
    expect(toggle?.type, `${group.key}: ${group.toggle}`).toBe('boolean');
    expect(toggle?.category, `${group.key}: ${group.toggle}`).toBe(group.key);
    expect(toggle?.name, `${group.key}: the app shows the name of ${group.toggle} as the title`).toBe(group.name);
  }
});

test('The settings of a group are only available while its title toggle is on', () => {
  for (const group of CUSTOM_SECTIONS) {
    if (!group.toggle)
      continue;
    /* Every other toggle is on, so that a cond on another feature's toggle is caught too */
    const off = { ...DEFAULT_SETTINGS, ...Object.fromEntries(settings.filter(s => s.type === 'boolean').map(s => [s.key, true])), [group.toggle]: false };
    for (const s of settings.filter(s => below(group.key).includes(s.category) && s.key !== group.toggle)) {
      expect(typeof s.cond, `${s.key} needs a cond on ${group.toggle}`).toBe('function');
      expect(s.cond(off), `${s.key} must be unavailable while ${group.toggle} is off`).toBe(false);
    }
  }
});

test('A group whose title toggle stays out of the spoiler log keeps all its settings out of it', () => {
  for (const group of CUSTOM_SECTIONS) {
    if (!group.toggle || settings.find(s => s.key === group.toggle)?.spoiler !== false)
      continue;
    for (const s of settings.filter(s => below(group.key).includes(s.category))) {
      expect(s.spoiler, `${s.key} needs spoiler: false, like ${group.toggle}`).toBe(false);
    }
  }
  /* The pranks are such a group (docs/custom/pranks.md) */
  expect(settings.find(s => s.key === 'pranks')?.spoiler).toBe(false);
  expect(groups.get('custom.versus.pranks')?.toggle).toBe('pranks');
});

test('The Versus page has one group per feature, each with its switch as the title, and no loose setting', () => {
  expect(CUSTOM_CATEGORIES.find(c => c.key === 'custom.versus')?.name).toBe('Versus');
  const loose = settings.filter(s => s.category === 'custom.versus').map(s => s.key);
  expect(loose, 'these settings sit loose on the Versus page, above the cards: give each the group of its feature as category (CUSTOM_SECTIONS, see CUSTOMIZING.md)').toEqual([]);
  const features = CUSTOM_SECTIONS.filter(s => s.parent === 'custom.versus');
  expect(features.map(s => s.key)).toEqual(expect.arrayContaining(['custom.versus.shop', 'custom.versus.pranks']));
  for (const feature of features) {
    expect(feature.toggle, `${feature.key} needs its on/off setting as toggle`).toBeTruthy();
  }
});
