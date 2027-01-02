import type { ReactNode, ComponentProps } from 'react';

import { useId } from 'react';
import { Tooltip } from './Tooltip';
import { NumberInput } from './NumberInput';
import { Label } from './Label';

type NumberInputFieldProps = {
  label?: string;
  tooltip?: ReactNode;
} & Omit<ComponentProps<typeof NumberInput>, 'id'>;

/* Fork: InputField for a number (NumberInput) */
export function NumberInputField({ label, tooltip, ...props }: NumberInputFieldProps) {
  const id = useId();

  return (
    <div className="flex flex-col gap-2">
      <span className="flex items-center gap-2"><Label htmlFor={id}>{label}</Label>{tooltip && <Tooltip>{tooltip}</Tooltip>}</span>
      <NumberInput id={id} {...props}/>
    </div>
  );
}
