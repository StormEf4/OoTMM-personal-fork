import type { ComponentProps } from 'react';

import { useState } from 'react';
import { Input } from './Input';

type NumberInputProps = {
  value: number;
  onChange: (value: number) => void;
  min?: number;
  max?: number;
} & Omit<ComponentProps<typeof Input>, 'value' | 'onChange' | 'min' | 'max' | 'type'>;

/*
 * Fork: a number to type in. What is typed stays as it is until the field is
 * left: a setting is kept between its limits at every change, so clearing the
 * field to type another number used to put the lowest one in front of it
 * (45 became 145). Only numbers that are allowed are passed on meanwhile.
 */
export function NumberInput({ value, onChange, min, max, ...props }: NumberInputProps) {
  const [draft, setDraft] = useState<string | null>(null);

  const onInput = (text: string) => {
    const n = Number(text);
    setDraft(text);
    if (text.trim() !== '' && Number.isFinite(n) && n >= (min ?? n) && n <= (max ?? n))
      onChange(n);
  };

  /* Left: the nearest number that is allowed */
  const onBlur = () => {
    const n = Number(draft);
    if (draft !== null && draft.trim() !== '' && Number.isFinite(n))
      onChange(Math.min(Math.max(n, min ?? n), max ?? n));
    setDraft(null);
  };

  return <Input type="number" min={min} max={max} value={draft ?? String(value)} onChange={onInput} onBlur={onBlur} {...props}/>;
}
