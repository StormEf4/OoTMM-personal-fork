import type { ComponentChildren } from 'preact';
import type { CustomSection } from '@ootmm/core';
import type { TabViewRoute } from '../nav';

import { useMemo } from 'preact/hooks';
import { LuWrench, LuSword, LuDrama, LuSwords, LuTornado, LuScrollText } from 'react-icons/lu';
import { CUSTOM_CATEGORIES, CUSTOM_SECTIONS, CUSTOM_SETTINGS } from '@ootmm/core';

import { useStore } from '@/app/store';
import { TabView } from '../nav';
import { Setting, SettingsPanel } from '../settings';
import { Card } from '../ui';
import { PrankSkyPictures } from '../custom/PrankSkyPictures';
import { ChaosEffectList, ChaosPageTools } from '../custom/ChaosEffects';
import changeLog from '../../../../../../CUSTOM_CHANGES.md?raw';

const ICONS: { [k: string]: TabViewRoute['icon'] } = {
  'custom.general': LuWrench,
  'custom.oot': LuSword,
  'custom.mm': LuDrama,
  'custom.versus': LuSwords,
  'custom.chaos': LuTornado,
};

/* Extra content a group shows below its settings */
const SECTION_EXTRAS: { [k: string]: () => ComponentChildren } = {
  'custom.versus.pranks.comedy': () => <PrankSkyPictures/>,
};

/* Groups drawn their own way instead of a grid of settings: the Chaos page's effects, a row each (switch and length) */
const SECTION_BODIES: { [k: string]: () => ComponentChildren } = Object.fromEntries(
  CUSTOM_SECTIONS.filter(s => s.parent === 'custom.chaos').map(s => [s.key, () => <ChaosEffectList section={s.key}/>]),
);

/* Extra content a page shows above its groups */
const PAGE_EXTRAS: { [k: string]: () => ComponentChildren } = {
  'custom.chaos': () => <ChaosPageTools/>,
};

/*
 * The settings of a group sit in up to three columns, as many as fit with a
 * column at least 17rem wide: the longest label then stays on one line, and
 * a wrapped label would push its input lower than its neighbours.
 */
const SETTINGS_COLUMNS = 'repeat(auto-fill, minmax(min(100%, max(17rem, (100% - 3rem) / 3)), 1fr))';

const settingsIn = (category: string) => (CUSTOM_SETTINGS as ReadonlyArray<{ key: string; category: string }>).filter(s => s.category === category);
const sectionsIn = (parent: string) => CUSTOM_SECTIONS.filter(s => s.parent === parent);

/* The inside of a group: its settings (except the one shown as its title), its extra content, then its own groups */
function SectionBody({ section }: { section: CustomSection }) {
  const settings = settingsIn(section.key).filter(s => s.key !== section.toggle);
  const Extra = SECTION_EXTRAS[section.key];
  const Body = SECTION_BODIES[section.key];

  if (Body)
    return <Body/>;

  return <>
    {settings.length > 0 &&
      <div className="grid gap-x-6 gap-y-4 items-start" style={{ gridTemplateColumns: SETTINGS_COLUMNS }}>
        {settings.map(s => <Setting key={s.key} setting={s.key}/>)}
      </div>
    }
    {Extra && <Extra/>}
    {sectionsIn(section.key).map(s => <SubSection key={s.key} section={s}/>)}
  </>;
}

/* The title of a group: its on/off setting when it has one, its name otherwise */
function SectionTitle({ section, level }: { section: CustomSection; level: 2 | 3 }) {
  return (
    <header>
      <div role="heading" aria-level={level} className={level === 2 ? 'text-xl font-bold' : 'text-lg font-semibold'}>
        {section.toggle ? <Setting setting={section.toggle}/> : section.name}
      </div>
      {section.description && <p className="mt-1 max-w-3xl opacity-70 text-pretty">{section.description}</p>}
    </header>
  );
}

/* A group inside another group: under a line, with a smaller title */
function SubSection({ section }: { section: CustomSection }) {
  return (
    <section className="flex flex-col gap-4 pt-4 border-t border-gray-400 dark:border-slate-700">
      <SectionTitle section={section} level={3}/>
      <SectionBody section={section}/>
    </section>
  );
}

/* A group of a page: a card of its own */
function Section({ section }: { section: CustomSection }) {
  return (
    <Card className="p-6 gap-5">
      <SectionTitle section={section} level={2}/>
      <SectionBody section={section}/>
    </Card>
  );
}

/* A page of the Custom tab: its description, its own settings, then its groups (CUSTOM_SECTIONS), each in a card */
function CustomCategory({ category }: { category: string }) {
  const description = CUSTOM_CATEGORIES.find(c => c.key === category)?.description;
  const hasSettings = settingsIn(category).length > 0;
  const sections = sectionsIn(category);
  const Extra = PAGE_EXTRAS[category];

  return (
    <main className="p-8 flex flex-col gap-6">
      {description && <p className="max-w-4xl opacity-70 text-pretty">{description}</p>}
      {Extra && <Extra/>}
      {hasSettings && <SettingsPanel category={category}/>}
      {!hasSettings && sections.length === 0 && <p className="opacity-70">No custom settings here yet. Run <code>pnpm custom:add</code> to add one.</p>}
      {sections.map(s => <Section key={s.key} section={s}/>)}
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

/* The pages, made once so that a page keeps its state; a page with a `cond` (the Chaos page) is only shown while it is true */
const PAGES = CUSTOM_CATEGORIES.map(c => ({
  cond: c.cond,
  route: {
    name: c.name,
    icon: ICONS[c.key],
    component: () => <CustomCategory category={c.key}/>,
  } as TabViewRoute,
}));

const CHANGE_LOG: TabViewRoute = { name: 'Change Log', icon: LuScrollText, component: ChangeLog };

export function GeneratorCustom() {
  /* Only which pages there are: drawn again for that, and not for each change on them */
  const shown = useStore(state => PAGES.filter(p => !p.cond || p.cond(state.settings)).map(p => p.route.name).join());
  const routes = useMemo(() => [...PAGES.filter(p => shown.split(',').includes(p.route.name)).map(p => p.route), CHANGE_LOG], [shown]);

  return <TabView routes={routes}/>;
}
