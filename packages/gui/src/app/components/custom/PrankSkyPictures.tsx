/*
 * Fork: Host Pranks, the pictures of the "Custom Sky" prank
 * (Custom > Versus > Host Pranks > Comedy). See docs/custom/pranks.md.
 *
 * A picture is turned into the game's sky format as soon as it is picked
 * (core/src/prank-sky.ts) and kept with the cosmetic files (prankSky1-4), so
 * it is still there the next time the app opens. It goes into the patch file
 * when a seed is generated.
 */
import type { Cosmetics } from '@ootmm/generator';

import { useEffect, useState } from 'react';
import { FaXmark } from 'react-icons/fa6';
import { PRANK_SKY_MAX, isPrankSky, makePrankSky, prankSkyPreview } from '@ootmm/core';

import { useStore } from '@/app/store';

/* Big pictures are shrunk before the conversion, the sky is 125 pixels wide anyway */
const MAX_SIDE = 1000;

async function convert(file: File): Promise<File> {
  const bitmap = await createImageBitmap(file);
  const scale = Math.min(1, MAX_SIDE / Math.max(bitmap.width, bitmap.height));
  const width = Math.max(1, Math.round(bitmap.width * scale));
  const height = Math.max(1, Math.round(bitmap.height * scale));
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  const ctx = canvas.getContext('2d')!;
  ctx.drawImage(bitmap, 0, 0, width, height);
  bitmap.close();
  const sky = makePrankSky(ctx.getImageData(0, 0, width, height).data, width, height);
  return new File([sky.buffer as ArrayBuffer], file.name, { type: 'application/octet-stream' });
}

async function preview(file: File): Promise<string | null> {
  const data = new Uint8Array(await file.arrayBuffer());
  if (!isPrankSky(data))
    return null;
  const { width, height, rgba } = prankSkyPreview(data);
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  const image = new ImageData(width, height);
  image.data.set(rgba);
  canvas.getContext('2d')!.putImageData(image, 0, 0);
  return canvas.toDataURL('image/png');
}

function Picture({ index }: { index: number }) {
  const key = `prankSky${index}` as keyof Cosmetics;
  const file = useStore(state => state.cosmetics[key]) as File | null;
  const setCosmetic = useStore(state => state.setCosmetic);
  const [src, setSrc] = useState<string | null>(null);
  const [error, setError] = useState<string | null>(null);

  useEffect(() => {
    let stale = false;
    setSrc(null);
    if (file instanceof File)
      preview(file).then(x => { if (!stale) setSrc(x); }).catch(() => {});
    return () => { stale = true; };
  }, [file]);

  const onInput = (e: Event) => {
    const input = e.currentTarget as HTMLInputElement;
    const picked = input.files && input.files[0];
    input.value = '';
    if (!picked)
      return;
    setError(null);
    convert(picked)
      .then(x => setCosmetic(key, x))
      .catch(() => setError('This file is not a picture the app can read.'));
  };

  const onRemove = (e: Event) => {
    e.preventDefault();
    setError(null);
    setCosmetic(key, null);
  };

  return (
    <div className="flex flex-col gap-1 min-w-0">
      <div className="ux-bg ux-border relative w-full aspect-[2/1] overflow-hidden">
        <input type="file" accept="image/*" title="Pick a picture" className="absolute inset-0 opacity-0 w-full h-full cursor-pointer" onInput={onInput}/>
        {src
          ? <img src={src} alt="" className="absolute inset-0 w-full h-full pointer-events-none"/>
          : <span className="absolute inset-0 flex items-center justify-center opacity-70 select-none pointer-events-none">{file ? 'No preview' : 'Add a picture'}</span>}
        {file && <button type="button" title="Remove" className="absolute top-1 right-1 p-1 rounded cursor-pointer bg-black/60 text-white hover:bg-black/80" onClick={onRemove}><FaXmark/></button>}
      </div>
      <span className="text-sm overflow-hidden text-ellipsis whitespace-nowrap">Sky {index}{file ? `: ${file.name}` : ''}</span>
      {error && <span className="text-sm text-red-600 dark:text-red-400">{error}</span>}
    </div>
  );
}

export function PrankSkyPictures() {
  const enabled = useStore(state => state.settings.pranks && state.settings.prankSky);

  if (!enabled)
    return null;

  return (
    <div className="mt-2 flex flex-col gap-4">
      <div>
        <h4 className="font-semibold">Custom Sky pictures</h4>
        <p className="opacity-70 max-w-3xl text-pretty">
          Add up to {PRANK_SKY_MAX} pictures before generating. They are saved in the patch file, so every player who patches with it gets them, and the host picks one in the host menu.
          Each picture is shown on all four sides of the sky, cut to twice as wide as it is tall, with its center square overhead. The previews show one side as the game will draw it: the bottom edge sits on the horizon, so a picture with its subject in the upper half works best. Where the ground doesn't hide it, the game shows a mirror image below the horizon.
        </p>
      </div>
      {/* Four in a row where they fit, two by two otherwise, never bigger than 256 x 128 */}
      <div className="grid grid-cols-2 xl:grid-cols-4 gap-4 max-w-[33rem] xl:max-w-[67rem]">
        {Array.from({ length: PRANK_SKY_MAX }, (_, i) => <Picture key={i} index={i + 1}/>)}
      </div>
    </div>
  );
}
