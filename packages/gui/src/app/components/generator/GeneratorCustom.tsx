import type { TabViewRoute } from '../nav';

import { LuWrench, LuSword, LuDrama, LuSwords, LuScrollText } from 'react-icons/lu';
import { CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS } from '@ootmm/core';

import { TabView } from '../nav';
import { SettingsPanel } from '../settings';
import { PrankSkyPictures } from '../custom/PrankSkyPictures';
import changeLog from '../../../../../../CUSTOM_CHANGES.md?raw';

const ICONS: { [k: string]: TabViewRoute['icon'] } = {
  'custom.general': LuWrench,
  'custom.oot': LuSword,
  'custom.mm': LuDrama,
  'custom.versus': LuSwords,
};

/* A page of the Custom tab: its own settings, then its sections (CUSTOM_SECTIONS), each under a heading */
function CustomCategory({ category }: { category: string }) {
  const hasSettings = (CUSTOM_SETTINGS as ReadonlyArray<{ category: string }>).some(s => s.category === category);
  const sections = CUSTOM_SECTIONS.filter(s => s.parent === category);

  return (
    <main className="p-8 flex flex-col gap-12">
      {hasSettings && <SettingsPanel category={category}/>}
      {!hasSettings && sections.length === 0 && <p className="opacity-70">No custom settings here yet. Run <code>pnpm custom:add</code> to add one.</p>}
      {sections.map(s => (
        <section key={s.key}>
          <h1 className="font-bold text-xl mb-4">{s.name}</h1>
          <SettingsPanel category={s.key}/>
          {s.key === 'custom.versus.pranks.comedy' && <PrankSkyPictures/>}
        </section>
      ))}
    </main>
  );
}

/* Render `code` spans from the markdown */
function inline(text: string) {
  return text.split('`').map((part, i) => i % 2 ? <code key={i} className="text-sm px-1 rounded bg-neutral-300 dark:bg-gray-800">{part}</code> : part);
}

function ChangeLog() {
  const lines = changeLog.split('\n');

  return (
    <main className="p-8 flex flex-col gap-1 max-w-4xl">
      {lines.map((line, i) => {
        if (line.startsWith('# ')) return <h1 key={i} className="font-bold text-2xl mb-2">{inline(line.slice(2))}</h1>;
        if (line.startsWith('## ')) return <h2 key={i} className="font-bold text-xl mt-6">{inline(line.slice(3))}</h2>;
        if (line.startsWith('### ')) return <h3 key={i} className="font-semibold text-lg mt-4">{inline(line.slice(4))}</h3>;
        if (line.startsWith('- ')) return <p key={i} className="pl-4">• {inline(line.slice(2))}</p>;
        if (line.trim() === '' || line.startsWith('<!--')) return null;
        return <p key={i}>{inline(line)}</p>;
      })}
    </main>
  );
}

const ROUTES: TabViewRoute[] = [
  ...CUSTOM_CATEGORIES.map(c => ({
    name: c.name,
    icon: ICONS[c.key],
    component: () => <CustomCategory category={c.key}/>,
  })),
  { name: 'Change Log', icon: LuScrollText, component: ChangeLog },
];

export function GeneratorCustom() {
  return <TabView routes={ROUTES}/>;
}
