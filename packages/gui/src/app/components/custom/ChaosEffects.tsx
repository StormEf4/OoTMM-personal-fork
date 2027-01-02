/*
 * Fork: the Custom > Chaos page, shown while General > Chaos Mode is on. One
 * row per Chaos Mode effect: its switch and, for an effect that lasts a while,
 * its length in seconds. The effects, their groups and their default lengths
 * come from CHAOS_EFFECTS (core/src/settings/custom.ts): a new effect shows up
 * here by itself. See docs/custom/chaos-mode.md.
 */
import { useId, useState } from 'react';
import { memo } from 'preact/compat';
import { CHAOS_EFFECTS, chaosLengthKey, chaosToggleKey } from '@ootmm/core';

import { useStore } from '@/app/store';
import { Button, Card, Checkbox, Input, Label, NumberInput, Tooltip } from '../ui';

type Effect = typeof CHAOS_EFFECTS[number];

/* As many columns as fit with a row at least 19rem wide */
const COLUMNS = 'repeat(auto-fill, minmax(min(100%, 19rem), 1fr))';

/* An effect's length on the page (custom.ts: chaosSettings) */
const LENGTH_MIN = 1;
const LENGTH_MAX = 600;

const lengthOf = (effect: Effect): number | undefined => ('length' in effect ? effect.length : undefined);

/* There are hundreds of rows: each only looks at its own two settings, so that a click doesn't draw all of them again */
const ChaosEffectRow = memo(({ effect }: { effect: Effect }) => {
  const id = useId();
  const toggle = chaosToggleKey(effect.key);
  const lengthKey = chaosLengthKey(effect.key);
  const length = lengthOf(effect);
  const on = useStore(state => !!(state.settings as any)[toggle]);
  const seconds = useStore(state => (state.settings as any)[lengthKey] as number);
  const patchSettings = useStore(state => state.patchSettings);

  return (
    <div className="flex items-center justify-between gap-3 min-h-11">
      <span className="flex items-center gap-2 min-w-0">
        <Checkbox id={id} checked={on} onChange={(v) => patchSettings({ [toggle]: v } as any)}/>
        <Label htmlFor={id}>{effect.name}</Label>
        <Tooltip>
          <p>{effect.description}</p>
          <p className="mt-2">{length !== undefined ? <>Default length: <strong>{length} seconds</strong></> : 'Happens once.'}</p>
        </Tooltip>
      </span>
      {length !== undefined ? (
        <span className={`flex items-center gap-1 ${on ? '' : 'opacity-50'}`} title={on ? undefined : `${effect.name} is off`}>
          <NumberInput
            className="w-20 text-right"
            aria-label={`${effect.name} Length (seconds)`}
            min={LENGTH_MIN}
            max={LENGTH_MAX}
            disabled={!on}
            value={seconds}
            onChange={(v) => patchSettings({ [lengthKey]: v } as any)}
          />
          <span className="opacity-70">s</span>
        </span>
      ) : (
        <span className="opacity-60 text-sm">once</span>
      )}
    </div>
  );
});

const switched = (effects: readonly Effect[], value: boolean) => Object.fromEntries(effects.map(e => [chaosToggleKey(e.key), value])) as any;

/* How many of some effects are on, and buttons for all of them at once */
function ChaosSwitches({ effects, label }: { effects: readonly Effect[]; label: string }) {
  const on = useStore(state => effects.filter(e => (state.settings as any)[chaosToggleKey(e.key)]).length);
  const patchSettings = useStore(state => state.patchSettings);

  return <>
    <span>{on} of {effects.length} {label}</span>
    <Button className="px-3 py-1" disabled={on === effects.length} onClick={() => patchSettings(switched(effects, true))}>All On</Button>
    <Button className="px-3 py-1" disabled={on === 0} onClick={() => patchSettings(switched(effects, false))}>All Off</Button>
  </>;
}

function ChaosRows({ effects }: { effects: readonly Effect[] }) {
  return (
    <div className="grid gap-x-8 gap-y-1" style={{ gridTemplateColumns: COLUMNS }}>
      {effects.map(e => <ChaosEffectRow key={e.key} effect={e}/>)}
    </div>
  );
}

/* The effects of each group of the page (CUSTOM_SECTIONS: custom.chaos.*) */
const IN_SECTION = new Map<string, Effect[]>();
for (const e of CHAOS_EFFECTS)
  IN_SECTION.set(e.section, [...(IN_SECTION.get(e.section) ?? []), e]);

export const ChaosEffectList = memo(({ section }: { section: string }) => {
  const effects = IN_SECTION.get(section) ?? [];

  return <>
    <div className="flex flex-wrap items-center gap-3 text-sm"><ChaosSwitches effects={effects} label="on"/></div>
    <ChaosRows effects={effects}/>
  </>;
});

/* The effects whose name, or else description, has every word looked for */
function found(text: string): Effect[] {
  const words = text.toLowerCase().split(/\s+/).filter(Boolean);
  if (!words.length)
    return [];
  const has = (s: string) => words.every(w => s.toLowerCase().includes(w));
  const named = CHAOS_EFFECTS.filter(e => has(e.name));
  return [...named, ...CHAOS_EFFECTS.filter(e => !has(e.name) && has(`${e.name} ${e.description}`))];
}

/* Above the groups: how many effects are on, buttons for all of them at once, and a search */
export function ChaosPageTools() {
  const [search, setSearch] = useState('');
  const none = useStore(state => !CHAOS_EFFECTS.some(e => (state.settings as any)[chaosToggleKey(e.key)]));
  const patchSettings = useStore(state => state.patchSettings);
  const effects = found(search);

  const defaultLengths = () => patchSettings(Object.fromEntries(CHAOS_EFFECTS.flatMap(e => {
    const length = lengthOf(e);
    return length !== undefined ? [[chaosLengthKey(e.key), length]] : [];
  })) as any);

  return <>
    <div className="flex flex-wrap items-center gap-3 font-semibold">
      <ChaosSwitches effects={CHAOS_EFFECTS} label="effects on"/>
      <Button className="px-3 py-1" onClick={defaultLengths}>Default Lengths</Button>
      <Input
        type="search"
        className="w-72 font-normal"
        placeholder="Find an effect"
        aria-label="Find an effect"
        value={search}
        onChange={setSearch}
      />
      {none && <span className="text-red-700 dark:text-red-400">With every effect off, Chaos Mode does nothing.</span>}
    </div>
    {search.trim() !== '' &&
      <Card className="p-6 gap-5">
        {effects.length > 0
          ? <>
            <div className="flex flex-wrap items-center gap-3 text-sm"><ChaosSwitches effects={effects} label="found are on"/></div>
            <ChaosRows effects={effects}/>
          </>
          : <p className="opacity-70">No effect has that in its name or description.</p>}
      </Card>}
  </>;
}
