/* Fork: the pages and groups of the Custom tab (CUSTOMIZING.md, "Add a setting by hand") */
import { expect, test } from 'vitest';
import { CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS } from '@ootmm/core';

const settings = CUSTOM_SETTINGS as ReadonlyArray<any>;
const pages = new Set(CUSTOM_CATEGORIES.map(c => c.key));
const groups = new Map(CUSTOM_SECTIONS.map(s => [s.key, s]));

test('Every setting of the Custom tab is on a page or in a group', () => {
  for (const s of settings) {
    if (s.category.startsWith('custom.')) {
      expect(pages.has(s.category) || groups.has(s.category), `${s.key} has the unknown category ${s.category}`).toBe(true);
    }
  }
});

test('Every group leads up to a page', () => {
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
  }
});

test('The setting a group shows as its title is a toggle of that group', () => {
  for (const group of CUSTOM_SECTIONS) {
    if (!group.toggle)
      continue;
    const toggle = settings.find(s => s.key === group.toggle);
    expect(toggle?.type, `${group.key}: ${group.toggle}`).toBe('boolean');
    expect(toggle?.category, `${group.key}: ${group.toggle}`).toBe(group.key);
  }
});

test('The Versus page has one group per feature, each with its switch as the title, and no loose setting', () => {
  expect(CUSTOM_CATEGORIES.find(c => c.key === 'custom.versus')?.name).toBe('Versus');
  expect(settings.filter(s => s.category === 'custom.versus').map(s => s.key)).toEqual([]);
  const features = CUSTOM_SECTIONS.filter(s => s.parent === 'custom.versus');
  expect(features.map(s => s.key)).toEqual(expect.arrayContaining(['custom.versus.shop', 'custom.versus.pranks']));
  for (const feature of features) {
    expect(feature.toggle, feature.key).toBeTruthy();
  }
});
