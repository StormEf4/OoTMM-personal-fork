/*
 * Fork: the Custom > Chaos page, shown while General > Chaos Mode is on. One
 * row per Chaos Mode effect: its switch and, for an effect that lasts a while,
 * its length in seconds. The effects, their groups and their default lengths
 * come from CHAOS_EFFECTS (core/src/settings/custom.ts): a new effect shows up
 * here by itself. See docs/custom/chaos-mode.md.
 */
import { useId } from 'react';
import { CHAOS_EFFECTS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';
import { SETTINGS } from '@ootmm/generator';

import { useStore } from '@/app/store';
import { Button, Checkbox, Input, Label, Tooltip } from '../ui';
import { SettingAvailability } from '../settings';

type Effect = typeof CHAOS_EFFECTS[number];

/* As many columns as fit with a row at least 19rem wide */
const COLUMNS = 'repeat(auto-fill, minmax(min(100%, 19rem), 1fr))';

const lengthOf = (effect: Effect): number | undefined => ('length' in effect ? effect.length : undefined);

function ChaosEffectRow({ effect }: { effect: Effect }) {
  const id = useId();
  const settings = useStore(state => state.settings) as any;
  const patchSettings = useStore(state => state.patchSettings);
  const toggle = chaosToggleKey(effect.key);
  const length = lengthOf(effect);
  const lengthKey = length !== undefined ? chaosLengthKey(effect.key) : undefined;
  const lengthData = lengthKey ? SETTINGS.find(s => s.key === lengthKey) as any : undefined;

  return (
    <div className="flex items-center justify-between gap-3 min-h-11">
      <span className="flex items-center gap-2 min-w-0">
        <Checkbox id={id} checked={!!settings[toggle]} onChange={(v) => patchSettings({ [toggle]: v } as any)}/>
        <Label htmlFor={id}>{effect.name}</Label>
        <Tooltip>
          <p>{effect.description}</p>
          <p className="mt-2">{length !== undefined ? <>Default length: <strong>{length} seconds</strong></> : 'Happens once.'}</p>
        </Tooltip>
      </span>
      {lengthKey && lengthData ? (
        <SettingAvailability condition={lengthData.cond}>
          <span className="flex items-center gap-1">
            <Input
              type="number"
              className="w-20 text-right"
              aria-label={lengthData.name}
              title={lengthData.name}
              min={lengthData.min}
              max={lengthData.max}
              value={String(settings[lengthKey])}
              onChange={(v) => patchSettings({ [lengthKey]: Number(v) } as any)}
            />
            <span className="opacity-70">s</span>
          </span>
        </SettingAvailability>
      ) : (
        <span className="opacity-60 text-sm">once</span>
      )}
    </div>
  );
}

/* The effects of one group of the page (CUSTOM_SECTIONS: custom.chaos.*) */
export function ChaosEffectList({ section }: { section: string }) {
  return (
    <div className="grid gap-x-8 gap-y-1" style={{ gridTemplateColumns: COLUMNS }}>
      {CHAOS_EFFECTS.filter(e => e.section === section).map(e => <ChaosEffectRow key={e.key} effect={e}/>)}
    </div>
  );
}

/* Above the groups: how many effects are on, and buttons for all of them at once */
export function ChaosPageTools() {
  const settings = useStore(state => state.settings) as any;
  const patchSettings = useStore(state => state.patchSettings);
  const on = CHAOS_EFFECTS.filter(e => settings[chaosToggleKey(e.key)]).length;

  const setAll = (value: boolean) => patchSettings(Object.fromEntries(CHAOS_EFFECTS.map(e => [chaosToggleKey(e.key), value])) as any);
  const defaultLengths = () => patchSettings(Object.fromEntries(CHAOS_EFFECTS.flatMap(e => {
    const length = lengthOf(e);
    return length !== undefined ? [[chaosLengthKey(e.key), length]] : [];
  })) as any);

  return (
    <div className="flex flex-wrap items-center gap-3">
      <span className="font-semibold">{on} of {CHAOS_EFFECTS.length} effects on</span>
      <Button className="px-3 py-1" onClick={() => setAll(true)}>All On</Button>
      <Button className="px-3 py-1" onClick={() => setAll(false)}>All Off</Button>
      <Button className="px-3 py-1" onClick={defaultLengths}>Default Lengths</Button>
      {on === 0 && <span className="text-red-700 dark:text-red-400">With every effect off, Chaos Mode does nothing.</span>}
    </div>
  );
}
