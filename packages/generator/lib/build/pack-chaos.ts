/*
 * Fork: Chaos Mode's effect packs, compressed when the app is built and not with every seed (docs/custom/code-space.md).
 * The game reads them with Custom_Chaos_Reader/reader.c.
 *
 * As in a zip, a pack becomes bytes and copies of what was there before, each written with a code that is shorter the
 * more often it comes up. But a zip brings its codes along in every file, and one code for every byte. Here:
 *
 *  - All the packs share their codes, one file for both games (chaos_codes.bin). So there can be many of them: which one
 *    comes next depends on where in an instruction it is and what the instruction does (chaosContext), as the second
 *    half of a load and that of a jump have little in common. They are made for these very packs: they are written
 *    a few times over, each time with the codes that would have been best for the time before.
 *  - Both games' packs are the same source built twice: Majora's Mask's is written as what differs from Ocarina of Time's.
 */
import { promises as fs } from 'fs';
import path from 'path';

import { bufReadU32BE, bufWriteU16BE, bufWriteU32BE } from '../combo/util/buffer';

/* The header of an overlay's file, for the generator (packages/tools/src/zovlc.c), and an effect pack's type in it */
const HEADER_SIZE = 64;
const OVL_TYPE_CHAOS_PACK = 0x12;

/* What follows the module's code and data in the file: its relocations, then this many bytes (ChaosModuleEnd) */
const END_SIZE = 16;

/* A packed pack: how long it was (4 bytes), where its instructions end and where its data does (2 each), then the codes */
const PACKED_HEADER = 8;

/* Symbols: a byte, then how long a copy is (LENGTH_BITS), of something new or from as far back as one of the last three */
const LENGTH_BITS = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 5, 6, 8];
const LENGTHS = LENGTH_BITS.length;
const LENGTH_FROM = LENGTH_BITS.map((_, i) => LENGTH_BITS.slice(0, i).reduce((n, bits) => n + (1 << bits), 1));
const LENGTH_MAX = LENGTH_FROM[LENGTHS - 1] + (1 << LENGTH_BITS[LENGTHS - 1]) - 1;
const LASTS = 3;
const SYMBOLS = 256 + LENGTHS * (1 + LASTS);

/* How far back a new copy is: a power of two and the bit after it, in bytes or (+ DISTANCE_WORDS) in whole words. One code
 * for each of the shortest lengths */
const DISTANCE_WORDS = 48;
const DISTANCES = 2 * DISTANCE_WORDS;
const DISTANCE_CODES = 4;

/* Where a symbol can be (chaosContext), and how many codes there are for all of that */
const CONTEXTS = 512;
const AFTER_COPY = CONTEXTS;
const CODES = 64;
const CODE_BITS = 13;

/* The codes' file: which one each context has, then how long each symbol's is, written with one more code: lengths up to
 * CODE_BITS, then runs of zeros */
const RUN_SHORT = CODE_BITS + 1;    /* 3 bits: 3 to 10 */
const RUN_LONG = CODE_BITS + 2;     /* 7 bits: 11 to 138 */

type Pack = {
  known: number;        /* How much of `data` isn't written: what the other game's pack was */
  data: Uint8Array;
  text: number;
  image: number;
};

/* What each symbol costs, in bits */
type Costs = { symbols: Float64Array; distances: Float64Array };

/* How often each came up */
type Group = { contexts: number[]; counts: Float64Array; bits: number };
type Counts = { symbols: Float64Array; distances: Float64Array };

/* What a pack is written as: how long each piece is, how far back it comes from (0: a byte as it is; -1 to -3: as the last ones) */
type Pieces = { length: Int32Array; from: Int32Array; count: number };

/* The class of each length */
const LENGTH_CLASS = new Uint8Array(LENGTH_MAX + 1);
LENGTH_FROM.forEach((from, i) => LENGTH_CLASS.fill(i, from, from + (1 << LENGTH_BITS[i])));

const distanceCode = (length: number) => length < 3 ? 0 : length < 4 ? 1 : length < 8 ? 2 : 3;

function distanceSlot(distance: number): number {
  const words = (distance & 3) === 0;
  const v = words ? distance >> 2 : distance;
  if (v < 4)
    return v + (words ? DISTANCE_WORDS : 0);
  const bits = 31 - Math.clz32(v);
  return bits * 2 + ((v >> (bits - 1)) & 1) + (words ? DISTANCE_WORDS : 0);
}

const distanceBits = (slot: number) => Math.max(0, ((slot % DISTANCE_WORDS) >> 1) - 1);

/* What the byte at `at` depends on. The same in Unpack_Context (Custom_Chaos_Reader/reader.c) */
export function chaosContext(data: Uint8Array, known: number, at: number, text: number, image: number, end: number): number {
  const o = at - known;
  const last = o ? data[at - 1] : 0;
  if (o < text) {
    const op = (o < 4 ? 0 : o & 3 ? data[at - (o & 3)] : data[at - 4]) >> 2;
    if ((o & 3) < 3)
      return (o & 3) * 64 + op;
    /* The low half of a number, after its high half; or of which registers, after some of them */
    const kind = op === 0 || op === 17 ? (last >> 3) & 3 : last === 0 ? 0 : last === 0xff ? 1 : last < 0x80 ? 2 : 3;
    return (3 + kind) * 64 + op;
  }
  if (o < image)
    return 448 + (o & 3) * 4 + (last === 0 ? 0 : last >= 0xc0 ? 1 : last < 0x40 ? 2 : 3);
  if (o >= end)
    return 480;
  return (o - image) & 1 ? 464 + (last >> 5) : 472 + (data[at - 2] >> 5);
}

/* The contexts of a whole pack */
function contexts(pack: Pack): Uint16Array {
  const { known, data, text, image } = pack;
  const all = new Uint16Array(data.length);
  for (let i = known; i < data.length; i++)
    all[i] = chaosContext(data, known, i, text, image, data.length - known - END_SIZE);
  return all;
}

/* What can be copied at each place: longer and longer, from further and further back. Lists of length, distance, after how
 * many there are */
function findCopies(pack: Pack): { at: Int32Array; copies: Int32Array } {
  const { known, data } = pack;
  const size = data.length;
  const at = new Int32Array(size + 1);
  let copies = new Int32Array(size * 4);
  let count = 0;
  const heads = new Int32Array(0x10000).fill(-1);
  const pairs = new Int32Array(0x10000).fill(-1);
  const before = new Int32Array(size);
  const hash = (i: number) => Math.imul(data[i] | data[i + 1] << 8 | data[i + 2] << 16, 0x9e3779b1) >>> 16;
  let best = 0;
  let bestWords = 0;

  const add = (i: number, from: number) => {
    const words = ((i - from) & 3) === 0;
    const enough = words ? bestWords : best;
    if (i + enough >= size || data[from + enough] !== data[i + enough])
      return;
    const most = Math.min(LENGTH_MAX, size - i);
    let n = 0;
    while (n < most && data[from + n] === data[i + n])
      n++;
    if (n <= enough)
      return;
    if (count + 2 > copies.length) {
      const more = new Int32Array(copies.length * 2);
      more.set(copies);
      copies = more;
    }
    copies[count++] = n;
    copies[count++] = i - from;
    if (words)
      bestWords = n;
    best = Math.max(best, n);
  };

  for (let i = 0; i < size; i++) {
    at[i] = count;
    if (i + 3 > size)
      continue;
    const h = hash(i);
    const pair = data[i] | data[i + 1] << 8;
    if (i >= known) {
      best = 1;
      bestWords = 1;
      if (pairs[pair] >= 0)
        add(i, pairs[pair]);
      for (let from = heads[h], tries = 60; from >= 0 && tries && best < LENGTH_MAX; from = before[from], tries--)
        add(i, from);
    }
    before[i] = heads[h];
    heads[h] = i;
    pairs[pair] = i;
  }
  at[size] = count;
  return { at, copies };
}

/* The pack in as few bits as these costs allow */
function choosePieces(pack: Pack, copies: ReturnType<typeof findCopies>, context: Uint16Array, codeOf: Uint16Array, costs: Costs): Pieces {
  const { known, data } = pack;
  const size = data.length;
  const { symbols, distances } = costs;
  const best = new Float64Array(size + 1).fill(Infinity);
  const length = new Int32Array(size + 1);
  const from = new Int32Array(size + 1);
  const after = new Uint8Array(size + 1);
  const lasts = new Int32Array((size + 1) * LASTS);

  best[known] = 0;
  lasts.set(firstLasts(known), known * LASTS);
  for (let i = known; i < size; i++) {
    const base = best[i];
    const code = codeOf[context[i] + (after[i] ? AFTER_COPY : 0)] * SYMBOLS;
    const [a, b, c] = [lasts[i * LASTS], lasts[i * LASTS + 1], lasts[i * LASTS + 2]];
    if (base === Infinity)
      continue;

    let cost = base + symbols[code + data[i]];
    if (cost < best[i + 1]) {
      best[i + 1] = cost;
      length[i + 1] = 1;
      from[i + 1] = 0;
      after[i + 1] = 0;
      lasts[(i + 1) * LASTS] = a;
      lasts[(i + 1) * LASTS + 1] = b;
      lasts[(i + 1) * LASTS + 2] = c;
    }

    const most = Math.min(LENGTH_MAX, size - i);
    for (let k = 0; k < LASTS; k++) {
      const distance = k === 0 ? a : k === 1 ? b : c;
      if (distance > i)
        continue;
      for (let n = 1; n <= most && data[i + n - 1] === data[i + n - 1 - distance]; n++) {
        const kind = LENGTH_CLASS[n];
        cost = base + symbols[code + 256 + (k + 1) * LENGTHS + kind] + LENGTH_BITS[kind];
        const to = i + n;
        if (cost < best[to]) {
          best[to] = cost;
          length[to] = n;
          from[to] = -1 - k;
          after[to] = 1;
          lasts[to * LASTS] = distance;
          lasts[to * LASTS + 1] = k === 0 ? b : a;
          lasts[to * LASTS + 2] = k === 2 ? b : c;
        }
      }
    }

    let shortest = 2;
    let shortestWords = 2;
    for (let j = copies.at[i]; j < copies.at[i + 1]; j += 2) {
      const longest = copies.copies[j];
      const distance = copies.copies[j + 1];
      const slot = distanceSlot(distance);
      const words = slot >= DISTANCE_WORDS;
      for (let n = words ? shortestWords : shortest; n <= longest; n++) {
        const kind = LENGTH_CLASS[n];
        cost = base + symbols[code + 256 + kind] + LENGTH_BITS[kind] + distances[distanceCode(n) * DISTANCES + slot] + distanceBits(slot);
        const to = i + n;
        if (cost < best[to]) {
          best[to] = cost;
          length[to] = n;
          from[to] = distance;
          after[to] = 1;
          lasts[to * LASTS] = distance;
          lasts[to * LASTS + 1] = a;
          lasts[to * LASTS + 2] = b;
        }
      }
      shortest = Math.max(shortest, longest + 1);
      if (words)
        shortestWords = longest + 1;
    }
  }

  let count = 0;
  for (let i = size; i > known; i -= length[i])
    count++;
  const pieces = { length: new Int32Array(count), from: new Int32Array(count), count };
  for (let i = size; i > known; i -= length[i]) {
    pieces.length[--count] = length[i];
    pieces.from[count] = from[i];
  }
  return pieces;
}

/* How far back the "last" copies were at the start: at the same place in the other game's pack */
const firstLasts = (known: number) => [known || 4, 8, 12];

/* Each symbol of a pack, in order: its context (+ AFTER_COPY after a copy), and what comes with it */
function eachPiece(pack: Pack, context: Uint16Array, pieces: Pieces, symbol: (context: number, symbol: number, bits: number, extra: number) => void, distance: (code: number, slot: number, bits: number, extra: number) => void) {
  let at = pack.known;
  let after = 0;
  for (let i = 0; i < pieces.count; i++) {
    const n = pieces.length[i];
    const from = pieces.from[i];
    if (from === 0) {
      symbol(context[at] + after, pack.data[at], 0, 0);
    } else {
      const kind = LENGTH_CLASS[n];
      symbol(context[at] + after, 256 + (from < 0 ? -from * LENGTHS : 0) + kind, LENGTH_BITS[kind], n - LENGTH_FROM[kind]);
      if (from > 0) {
        const slot = distanceSlot(from);
        const bits = distanceBits(slot);
        const v = slot >= DISTANCE_WORDS ? from >> 2 : from;
        distance(distanceCode(n), slot, bits, v & ((1 << bits) - 1));
      }
    }
    after = from ? AFTER_COPY : 0;
    at += n;
  }
}

/* How long the best codes are for symbols that come up this often, none longer than `most` bits; 0: it never does */
export function codeLengths(counts: ArrayLike<number>, most: number): Uint8Array {
  const lengths = new Uint8Array(counts.length);
  const used = Array.from(counts, (count, symbol) => ({ count, symbol })).filter(s => s.count > 0);
  if (used.length < 2) {
    used.forEach(s => { lengths[s.symbol] = 1; });
    return lengths;
  }
  /* Package-merge: `most` times over, pair up what there is and put the symbols among the pairs, by how often they come up.
   * Each time that a symbol is in the first 2n - 2 of the end, its code is a bit longer */
  type Package = { count: number; symbols: number[] };
  const symbols: Package[] = used.map(s => ({ count: s.count, symbols: [s.symbol] })).sort((a, b) => a.count - b.count || a.symbols[0] - b.symbols[0]);
  let list = symbols;
  for (let i = 1; i < most; i++) {
    const merged: Package[] = [];
    let k = 0;
    for (let j = 0; j + 1 < list.length; j += 2) {
      const pair = { count: list[j].count + list[j + 1].count, symbols: list[j].symbols.concat(list[j + 1].symbols) };
      while (k < symbols.length && symbols[k].count <= pair.count)
        merged.push(symbols[k++]);
      merged.push(pair);
    }
    while (k < symbols.length)
      merged.push(symbols[k++]);
    list = merged;
  }
  for (const pack of list.slice(0, 2 * used.length - 2))
    pack.symbols.forEach(symbol => { lengths[symbol]++; });
  return lengths;
}

/* The codes themselves: those of a length follow each other in the symbols' order, each length after the one before */
function codeValues(lengths: Uint8Array): Uint16Array {
  const values = new Uint16Array(lengths.length);
  let next = 0;
  for (let n = 1; n <= CODE_BITS; n++) {
    for (let i = 0; i < lengths.length; i++) {
      if (lengths[i] === n)
        values[i] = next++;
    }
    next <<= 1;
  }
  return values;
}

/* Bits, the first one highest */
class BitWriter {
  private bytes: number[] = [];
  private byte = 0;
  private left = 8;

  put(value: number, bits: number) {
    for (let i = bits - 1; i >= 0; i--) {
      this.byte = this.byte << 1 | ((value >> i) & 1);
      if (--this.left === 0) {
        this.bytes.push(this.byte);
        this.byte = 0;
        this.left = 8;
      }
    }
  }

  end(): Uint8Array {
    if (this.left < 8)
      this.put(0, this.left);
    return Uint8Array.from(this.bytes);
  }
}

/* The codes all packs share: which one each context has (+ CONTEXTS: after a copy), and how long each symbol's is */
export type ChaosCodes = { codeOf: Uint8Array; symbols: Uint8Array; distances: Uint8Array };

const entropy = (counts: Float64Array) => {
  let total = 0;
  let sum = 0;
  for (const n of counts) {
    if (n > 0) {
      total += n;
      sum += n * Math.log2(n);
    }
  }
  return total ? total * Math.log2(total) - sum : 0;
};

/* What it costs to write that a code has one more symbol, in bits */
const SYMBOL_PRICE = 5;

/* Contexts whose symbols are much alike get the same code, until there are only CODES of them */
function shareCodes(counts: Float64Array): Uint16Array {
  const codeOf = new Uint16Array(2 * CONTEXTS);
  const groups: Group[] = [];
  for (let context = 0; context < 2 * CONTEXTS; context++) {
    const own = counts.slice(context * SYMBOLS, (context + 1) * SYMBOLS);
    if (own.some(n => n > 0))
      groups.push({ contexts: [context], counts: own, bits: entropy(own) });
  }
  const both = new Float64Array(SYMBOLS);
  const worse = (a: Group, b: Group) => {
    let shared = 0;
    for (let i = 0; i < SYMBOLS; i++) {
      both[i] = a.counts[i] + b.counts[i];
      if (a.counts[i] > 0 && b.counts[i] > 0)
        shared++;
    }
    return entropy(both) - a.bits - b.bits - shared * SYMBOL_PRICE;
  };
  const cost = groups.map((a, i) => groups.map((b, j) => j > i ? worse(a, b) : 0));
  const left = new Set(groups.keys());
  while (left.size > 1) {
    let least = Infinity;
    let [x, y] = [0, 0];
    for (const i of left) {
      for (const j of left) {
        if (j > i && cost[i][j] < least)
          [least, x, y] = [cost[i][j], i, j];
      }
    }
    if (left.size <= CODES && least >= 0)
      break;
    const into = groups[x];
    into.contexts.push(...groups[y].contexts);
    into.counts = into.counts.map((n, i) => n + groups[y].counts[i]);
    into.bits = entropy(into.counts);
    left.delete(y);
    for (const i of left) {
      if (i !== x)
        cost[Math.min(i, x)][Math.max(i, x)] = worse(groups[i], into);
    }
  }
  /* (A context that never came up has the first) */
  [...left].forEach((group, code) => groups[group].contexts.forEach(context => { codeOf[context] = code; }));
  return codeOf;
}

/* How long the codes for these counts are. What never came up yet still costs something: the next round may want it */
function costsOf(counts: Counts, guess: boolean): Costs {
  const lengths = (all: Float64Array, size: number) => {
    const out = new Float64Array(all.length);
    for (let at = 0; at < all.length; at += size) {
      const own = all.slice(at, at + size);
      const total = own.reduce((a, b) => a + b, 0);
      if (!total)
        out.fill(size === SYMBOLS ? 9 : 6, at, at + size);
      else if (guess)
        out.set(own.map(n => Math.min(16, -Math.log2((n + 0.02) / total))), at);
      else
        out.set(Float64Array.from(codeLengths(own, CODE_BITS), n => n || 20), at);
    }
    return out;
  };
  return { symbols: lengths(counts.symbols, SYMBOLS), distances: lengths(counts.distances, DISTANCES) };
}

function writeCodes(codes: ChaosCodes): Uint8Array {
  /* Lengths, in runs */
  const tokens: [number, number, number][] = [];
  for (const all of [codes.symbols, codes.distances]) {
    for (let i = 0; i < all.length;) {
      let zeros = 0;
      while (i + zeros < all.length && all[i + zeros] === 0 && zeros < 138)
        zeros++;
      if (zeros >= 11)
        tokens.push([RUN_LONG, 7, zeros - 11]);
      else if (zeros >= 3)
        tokens.push([RUN_SHORT, 3, zeros - 3]);
      else {
        tokens.push([all[i], 0, 0]);
        zeros = 1;
      }
      i += zeros;
    }
  }
  const counts = new Float64Array(16);
  tokens.forEach(([token]) => counts[token]++);
  const lengths = codeLengths(counts, 7);
  const values = codeValues(lengths);
  const bits = new BitWriter();
  codes.codeOf.forEach(code => bits.put(code, 8));
  lengths.forEach(n => bits.put(n, 4));
  for (const [token, extraBits, extra] of tokens) {
    bits.put(values[token], lengths[token]);
    bits.put(extra, extraBits);
  }
  /* First, how many symbols have a code: the memory they need */
  const used = codes.symbols.reduce((n, length) => n + (length ? 1 : 0), 0) + codes.distances.reduce((n, length) => n + (length ? 1 : 0), 0);
  const packed = bits.end();
  const out = new Uint8Array(4 + packed.length);
  bufWriteU32BE(out, 0, used);
  out.set(packed, 4);
  return out;
}

function writePack(pack: Pack, context: Uint16Array, pieces: Pieces, codes: ChaosCodes, values: { symbols: Uint16Array[]; distances: Uint16Array[] }): Uint8Array {
  const bits = new BitWriter();
  eachPiece(pack, context, pieces, (context, symbol, extraBits, extra) => {
    const code = codes.codeOf[context];
    bits.put(values.symbols[code][symbol], codes.symbols[code * SYMBOLS + symbol]);
    bits.put(extra, extraBits);
  }, (code, slot, extraBits, extra) => {
    bits.put(values.distances[code][slot], codes.distances[code * DISTANCES + slot]);
    bits.put(extra, extraBits);
  });
  const packed = bits.end();
  const out = new Uint8Array(PACKED_HEADER + packed.length);
  bufWriteU32BE(out, 0, pack.data.length - pack.known);
  bufWriteU16BE(out, 4, pack.text);
  bufWriteU16BE(out, 6, pack.image);
  out.set(packed, PACKED_HEADER);
  return out;
}

/* A pack as it is before it is written. other: the other game's, which it follows */
function readPack(raw: Uint8Array, other: Uint8Array = new Uint8Array(0)): Pack {
  const image = bufReadU32BE(raw, raw.length - END_SIZE);
  /* Its instructions end with the last `jr ra`, and the one after it */
  let text = 0;
  for (let i = 0; i + 8 <= image; i += 4) {
    if (bufReadU32BE(raw, i) === 0x03e00008)
      text = i + 8;
  }
  const data = new Uint8Array(other.length + raw.length);
  data.set(other);
  data.set(raw, other.length);
  return { known: other.length, data, text, image };
}

/* The packs, packed, and the codes they share. Each is a pack of Ocarina of Time and the same one of Majora's Mask */
export function packChaosPacks(raws: { oot: Uint8Array; mm: Uint8Array }[], rounds = 5) {
  const packs = raws.flatMap(({ oot, mm }) => [readPack(oot), readPack(mm, oot)]);
  const context = packs.map(contexts);
  const copies = packs.map(findCopies);
  const pieces: Pieces[] = [];
  let codeOf: Uint16Array = Uint16Array.from({ length: 2 * CONTEXTS }, (_, i) => i);
  let costs: Costs = { symbols: new Float64Array(2 * CONTEXTS * SYMBOLS).fill(8.5), distances: new Float64Array(DISTANCE_CODES * DISTANCES).fill(6) };
  let counts: Counts = { symbols: new Float64Array(0), distances: new Float64Array(0) };

  for (let round = 0; round < rounds; round++) {
    const count = () => {
      counts = { symbols: new Float64Array(2 * CONTEXTS * SYMBOLS), distances: new Float64Array(DISTANCE_CODES * DISTANCES) };
      packs.forEach((pack, i) => eachPiece(pack, context[i], pieces[i],
        (context, symbol) => { counts.symbols[codeOf[context] * SYMBOLS + symbol]++; },
        (code, slot) => { counts.distances[code * DISTANCES + slot]++; }));
    };
    packs.forEach((pack, i) => { pieces[i] = choosePieces(pack, copies[i], context[i], codeOf, costs); });
    count();
    if (round === 1) {
      codeOf = shareCodes(counts.symbols);
      count();
    }
    costs = costsOf(counts, round < rounds - 2);
  }

  const lengthsOf = (all: Float64Array, size: number, many: number) => {
    const out = new Uint8Array(size * many);
    for (let i = 0; i < many; i++)
      out.set(codeLengths(all.slice(i * size, (i + 1) * size), CODE_BITS), i * size);
    return out;
  };
  const codes: ChaosCodes = {
    codeOf: Uint8Array.from(codeOf),
    symbols: lengthsOf(counts.symbols, SYMBOLS, CODES),
    distances: lengthsOf(counts.distances, DISTANCES, DISTANCE_CODES),
  };
  const values = {
    symbols: [...Array(CODES).keys()].map(i => codeValues(codes.symbols.subarray(i * SYMBOLS, (i + 1) * SYMBOLS))),
    distances: [...Array(DISTANCE_CODES).keys()].map(i => codeValues(codes.distances.subarray(i * DISTANCES, (i + 1) * DISTANCES))),
  };
  const packed = packs.map((pack, i) => writePack(pack, context[i], pieces[i], codes, values));
  return { codes: writeCodes(codes), packs: raws.map((_, i) => ({ oot: packed[2 * i], mm: packed[2 * i + 1] })) };
}

/* The packs of a build, in place: their headers are left as they are */
export async function packChaos(binDir: string) {
  const read = async (game: string) => {
    const dir = path.join(binDir, 'ovl', game);
    const names = (await fs.readdir(dir)).filter(name => name.endsWith('.zovlc'));
    const files = await Promise.all(names.map(async name => ({ path: path.join(dir, name), data: new Uint8Array(await fs.readFile(path.join(dir, name))) })));
    return files.filter(file => bufReadU32BE(file.data, 0x08) === OVL_TYPE_CHAOS_PACK);
  };
  const id = (file: { data: Uint8Array }) => bufReadU32BE(file.data, 0x0c);
  const [oot, mm] = await Promise.all([read('oot'), read('mm')]);
  oot.sort((a, b) => id(a) - id(b));
  const pairs = oot.map(file => ({ oot: file, mm: mm.find(other => id(other) === id(file)) }));
  const alone = pairs.find(pair => !pair.mm);
  if (alone || mm.length !== oot.length)
    throw new Error(`Chaos Mode's packs aren't the same in both games${alone ? `: ${alone.oot.path}` : ''}`);

  const { codes, packs } = packChaosPacks(pairs.map(pair => ({ oot: pair.oot.data.subarray(HEADER_SIZE), mm: pair.mm!.data.subarray(HEADER_SIZE) })));
  await fs.writeFile(path.join(binDir, 'chaos_codes.bin'), codes);
  for (const [i, pair] of pairs.entries()) {
    for (const [file, packed] of [[pair.oot, packs[i].oot], [pair.mm!, packs[i].mm]] as const)
      await fs.writeFile(file.path, Buffer.concat([file.data.subarray(0, HEADER_SIZE), packed]));
  }
}
