#include <limits.h>

static void _t2(inv_xform, Int, DIMS)(Int* p);

/* private functions ------------------------------------------------------- */

/* inverse lifting transform of 4-vector */
static void
_t1(inv_lift, Int)(Int* p, ptrdiff_t s)
{
  UInt x, y, z, w;
  x = *p; p += s;
  y = *p; p += s;
  z = *p; p += s;
  w = *p; p += s;

  /*
  ** non-orthogonal transform
  **
  **       ( 4  6 -4 -1) (x)
  ** 1/4 * ( 4  2  4  5) (y)
  **       ( 4 -2  4 -5) (z)
  **       ( 4 -6 -4  1) (w)
  **
  ** unsigned arithmetic is used to avoid integer overflow
  */
  y += (Int)w >> 1; w -= (Int)y >> 1;
  y += w; w <<= 1; w -= y;
  z += x; x <<= 1; x -= z;
  y += z; z <<= 1; z -= y;
  w += x; x <<= 1; x -= w;

  p -= s; *p = (Int)w;
  p -= s; *p = (Int)z;
  p -= s; *p = (Int)y;
  p -= s; *p = (Int)x;
}

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
/* bias values such that truncation is equivalent to round to nearest */
static void
_t1(inv_round, UInt)(UInt* ublock, uint n, uint m, uint prec)
{
  /* add 1/6 ulp to unbias errors */
  if (prec < (uint)(CHAR_BIT * sizeof(UInt) - 1)) {
    /* the first m values (0 <= m <= n) have one more bit of precision */
    n -= m;
    while (m--) *ublock++ += ((NBMASK >> 2) >> prec);
    while (n--) *ublock++ += ((NBMASK >> 1) >> prec);
  }
}
#endif

/* map two's complement signed integer to negabinary unsigned integer */
static Int
_t1(uint2int, UInt)(UInt x)
{
  return (Int)((x ^ NBMASK) - NBMASK);
}

/* reorder unsigned coefficients and convert to signed integer */
static void
_t1(inv_order, Int)(const UInt* ublock, Int* iblock, const uchar* perm, uint n)
{
  do
    iblock[*perm++] = _t1(uint2int, UInt)(*ublock++);
  while (--n);
}

/* consume up to max_skip consecutive zero bits; return number of zeros skipped */
inline_ uint
stream_skip_zeros(bitstream* s, uint max_skip)
{
  uint skipped = 0;
  while (skipped < max_skip) {
    if (!s->bits) {
      s->buffer = stream_read_word(s);
      s->bits = wsize;
    }
    if (s->buffer) {
      uint tz = zfp_ctz64((uint64)s->buffer);
      uint take = MIN(tz, max_skip - skipped);
      s->buffer >>= take;
      s->bits -= take;
      skipped += take;
      break;
    }
    else {
      uint take = MIN((uint)s->bits, max_skip - skipped);
      s->bits -= take;
      skipped += take;
    }
  }
  return skipped;
}

#if DIMS == 1
/* fast single-register decoder for 1D fixed-rate blocks (minbits == maxbits <= 64) */
static uint
_t1(decode_4_ints_inline, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, UInt* restrict_ data)
{
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint bits = maxbits;
  uint k = intprec, m = 0, n = 0;
  UInt u0 = 0, u1 = 0, u2 = 0, u3 = 0;
  uint64 raw = maxbits ? stream_read_bits(stream, maxbits) : 0;

  /* phase 1: skip leading zero bit planes */
  if (bits && k > kmin) {
    uint max_skip = MIN(k - kmin, bits);
    uint skip = raw ? zfp_ctz64(raw) : 64u;
    skip = MIN(skip, max_skip);
    if (skip) {
      if (skip < 64)
        raw >>= skip;
      else
        raw = 0;
      k -= skip;
      bits -= skip;
      if (!bits)
        m = 4;
    }
  }

  /* phase 2: active group-test loop (n < 4) */
  while (bits && k > kmin && n < 4) {
    uint64 x;
    k--;
    m = MIN(n, bits);
    bits -= m;
    x = raw & (((uint64)1 << m) - 1);
    raw >>= m;
    for (; bits && n < 4; n++, m = n) {
      uint g = (uint)(raw & 1u);
      raw >>= 1;
      bits--;
      if (g) {
        uint max_steps = MIN(bits, 3u - n);
        if (max_steps) {
          uint tz = raw ? zfp_ctz64(raw) : 64u;
          if (tz < max_steps) {
            raw >>= tz + 1;
            n += tz;
            bits -= tz + 1;
          }
          else {
            raw >>= max_steps;
            n += max_steps;
            bits -= max_steps;
          }
        }
        x |= (uint64)1 << n;
      }
      else {
        m = 4;
        break;
      }
    }
    u0 |= (UInt)(x & 1u) << k;
    u1 |= (UInt)((x >> 1) & 1u) << k;
    u2 |= (UInt)((x >> 2) & 1u) << k;
    u3 |= (UInt)((x >> 3) & 1u) << k;
  }

  /* phase 3: saturated loop (n == 4) */
  while (bits && k > kmin) {
    uint64 x;
    k--;
    m = MIN(4u, bits);
    bits -= m;
    x = raw & (((uint64)1 << m) - 1);
    raw >>= m;
    u0 |= (UInt)(x & 1u) << k;
    u1 |= (UInt)((x >> 1) & 1u) << k;
    u2 |= (UInt)((x >> 2) & 1u) << k;
    u3 |= (UInt)((x >> 3) & 1u) << k;
  }

  data[0] = u0;
  data[1] = u1;
  data[2] = u2;
  data[3] = u3;

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
  if (bits) {
    m = 0;
    k--;
  }
  _t1(inv_round, UInt)(data, 4, m, intprec - k);
#endif

  return maxbits;
}
#endif

/* decompress sequence of size <= 64 unsigned integers */
static uint
_t1(decode_few_ints, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint bits = maxbits;
  uint i, k = intprec, m = 0, n = 0;
  uint64 x;

  /* initialize data array to all zeros */
  for (i = 0; i < size; i++)
    data[i] = 0;

  if (wsize < 32) {
    /*
    ** With narrow bitstream words (8- or 16-bit), stream_read_bits and
    ** stream_skip_zeros refill frequently and add overhead on short fixed-rate
    ** blocks; keep the compact single-loop decoder.
    */
    for (k = intprec, m = n = 0; bits && (m = 0, k-- > kmin);) {
      /* step 1: decode first n bits of bit plane #k */
      m = MIN(n, bits);
      bits -= m;
      x = stream_read_bits(&s, m);
      /* step 2: unary run-length decode remainder of bit plane */
      for (; bits && n < size; n++, m = n) {
        bits--;
        if (stream_read_bit(&s)) {
          /* positive group test; scan for next one-bit */
          for (; bits && n < size - 1; n++) {
            bits--;
            if (stream_read_bit(&s))
              break;
          }
          /* set bit and continue decoding bit plane */
          x += (uint64)1 << n;
        }
        else {
          /* negative group test; done with bit plane */
          m = size;
          break;
        }
      }
      /* step 3: deposit bit plane from x */
      for (i = 0; x; i++, x >>= 1)
        data[i] += (UInt)(x & 1u) << k;
    }

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
    /* bias values to achieve proper rounding */
    _t1(inv_round, UInt)(data, size, m, intprec - k);
#endif

    *stream = s;
    return maxbits - bits;
  }

  /* phase 1: skip leading zero bit planes */
  if (bits && k > kmin) {
    uint max_skip = MIN(k - kmin, bits);
    uint skip = stream_skip_zeros(&s, max_skip);
    k -= skip;
    bits -= skip;
    if (!bits)
      m = size;
  }

  /* phase 2: active group-test loop (n < size) */
  while (bits && k > kmin && n < size) {
    k--;
    m = MIN(n, bits);
    bits -= m;
    x = stream_read_bits(&s, m);
    for (; bits && n < size; n++, m = n) {
      bits--;
      if (stream_read_bit(&s)) {
        uint max_steps = MIN(bits, size - 1 - n);
        if (max_steps) {
          uint zeros = stream_skip_zeros(&s, max_steps);
          n += zeros;
          bits -= zeros;
          if (zeros < max_steps) {
            s.buffer >>= 1;
            s.bits--;
            bits--;
          }
        }
        x += (uint64)1 << n;
      }
      else {
        m = size;
        break;
      }
    }
    /* deposit bit plane from x via sparse CTZ scatter */
    if (x) {
      UInt bit = (UInt)1 << k;
      do {
        data[zfp_ctz64(x)] += bit;
        x &= x - 1;
      } while (x);
    }
  }

  /* phase 3: saturated loop (n == size) */
  if (size == 4) {
    UInt u0 = data[0], u1 = data[1], u2 = data[2], u3 = data[3];
    while (bits && k > kmin) {
      k--;
      m = MIN(4u, bits);
      bits -= m;
      x = stream_read_bits(&s, m);
      u0 |= (UInt)(x & 1u) << k;
      u1 |= (UInt)((x >> 1) & 1u) << k;
      u2 |= (UInt)((x >> 2) & 1u) << k;
      u3 |= (UInt)((x >> 3) & 1u) << k;
    }
    data[0] = u0;
    data[1] = u1;
    data[2] = u2;
    data[3] = u3;
  }
  else if (size == 16) {
    while (bits && k > kmin) {
      k--;
      m = MIN(16u, bits);
      bits -= m;
      x = stream_read_bits(&s, m);
      for (i = 0; i < 16; i++)
        data[i] |= (UInt)((x >> i) & 1u) << k;
    }
  }
  else {
    while (bits && k > kmin) {
      k--;
      m = MIN(size, bits);
      bits -= m;
      x = stream_read_bits(&s, m);
      if (x) {
        UInt bit = (UInt)1 << k;
        do {
          data[zfp_ctz64(x)] += bit;
          x &= x - 1;
        } while (x);
      }
    }
  }

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
  /* bias values to achieve proper rounding */
  if (bits) {
    m = 0;
    k--;
  }
  _t1(inv_round, UInt)(data, size, m, intprec - k);
#endif

  *stream = s;
  return maxbits - bits;
}

/* decompress sequence of size > 64 unsigned integers */
static uint
_t1(decode_many_ints, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint bits = maxbits;
  uint i, k, m, n;

  /* initialize data array to all zeros */
  for (i = 0; i < size; i++)
    data[i] = 0;

  /* decode one bit plane at a time from MSB to LSB */
  for (k = intprec, m = n = 0; bits && (m = 0, k-- > kmin);) {
    /* step 1: decode first n bits of bit plane #k */
    m = MIN(n, bits);
    bits -= m;
    for (i = 0; i < m; i++)
      if (stream_read_bit(&s))
        data[i] += (UInt)1 << k;
    /* step 2: unary run-length decode remainder of bit plane */
    for (; bits && n < size; n++, m = n) {
      bits--;
      if (stream_read_bit(&s)) {
        /* positive group test; scan for next one-bit */
        for (; bits && n < size - 1; n++) {
          bits--;
          if (stream_read_bit(&s))
            break;
        }
        /* set bit and continue decoding bit plane */
        data[n] += (UInt)1 << k;
      }
      else {
        /* negative group test; done with bit plane */
        m = size;
        break;
      }
    }
  }

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
  /* bias values to achieve proper rounding */
  _t1(inv_round, UInt)(data, size, m, intprec - k);
#endif

  *stream = s;
  return maxbits - bits;
}

/* decompress sequence of size <= 64 unsigned integers with no rate constraint */
static uint
_t1(decode_few_ints_prec, UInt)(bitstream* restrict_ stream, uint maxprec, UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  bitstream_offset offset = stream_rtell(&s);
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint i, k = intprec, n = 0;

  /* initialize data array to all zeros */
  for (i = 0; i < size; i++)
    data[i] = 0;

  /* phase 1: skip leading zero bit planes */
  if (k > kmin) {
    uint skip = stream_skip_zeros(&s, k - kmin);
    k -= skip;
  }

  /* phase 2: active group-test loop (n < size) */
  while (k > kmin && n < size) {
    uint64 x;
    k--;
    x = stream_read_bits(&s, n);
    for (; n < size && stream_read_bit(&s); x += (uint64)1 << n, n++) {
      uint rem_slots = size - 1 - n;
      if (rem_slots) {
        uint zeros = stream_skip_zeros(&s, rem_slots);
        n += zeros;
        if (zeros < rem_slots) {
          s.buffer >>= 1;
          s.bits--;
        }
      }
    }
    /* deposit bit plane from x via sparse CTZ scatter */
    if (x) {
      UInt bit = (UInt)1 << k;
      do {
        data[zfp_ctz64(x)] += bit;
        x &= x - 1;
      } while (x);
    }
  }

  /* phase 3: saturated loop (n == size) */
  if (size == 4) {
    UInt u0 = data[0], u1 = data[1], u2 = data[2], u3 = data[3];
    while (k > kmin) {
      uint64 x;
      k--;
      x = stream_read_bits(&s, 4);
      u0 |= (UInt)(x & 1u) << k;
      u1 |= (UInt)((x >> 1) & 1u) << k;
      u2 |= (UInt)((x >> 2) & 1u) << k;
      u3 |= (UInt)((x >> 3) & 1u) << k;
    }
    data[0] = u0;
    data[1] = u1;
    data[2] = u2;
    data[3] = u3;
  }
  else if (size == 16) {
    while (k > kmin) {
      uint64 x;
      k--;
      x = stream_read_bits(&s, 16);
      for (i = 0; i < 16; i++)
        data[i] |= (UInt)((x >> i) & 1u) << k;
    }
  }
  else {
    while (k > kmin) {
      uint64 x;
      k--;
      x = stream_read_bits(&s, size);
      if (x) {
        UInt bit = (UInt)1 << k;
        do {
          data[zfp_ctz64(x)] += bit;
          x &= x - 1;
        } while (x);
      }
    }
  }

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
  /* bias values to achieve proper rounding */
  k--;
  _t1(inv_round, UInt)(data, size, 0, intprec - k);
#endif

  *stream = s;
  return (uint)(stream_rtell(&s) - offset);
}

/* decompress sequence of size > 64 unsigned integers with no rate constraint */
static uint
_t1(decode_many_ints_prec, UInt)(bitstream* restrict_ stream, uint maxprec, UInt* restrict_ data, uint size)
{
  /* make a copy of bit stream to avoid aliasing */
  bitstream s = *stream;
  bitstream_offset offset = stream_rtell(&s);
  uint intprec = (uint)(CHAR_BIT * sizeof(UInt));
  uint kmin = intprec > maxprec ? intprec - maxprec : 0;
  uint i, k, n;

  /* initialize data array to all zeros */
  for (i = 0; i < size; i++)
    data[i] = 0;

  /* decode one bit plane at a time from MSB to LSB */
  for (k = intprec, n = 0; k-- > kmin;) {
    /* step 1: decode first n bits of bit plane #k */
    for (i = 0; i < n; i++)
      if (stream_read_bit(&s))
        data[i] += (UInt)1 << k;
    /* step 2: unary run-length decode remainder of bit plane */
    for (; n < size && stream_read_bit(&s); data[n] += (UInt)1 << k, n++)
      for (; n < size - 1 && !stream_read_bit(&s); n++)
        ;
  }

#if ZFP_ROUNDING_MODE == ZFP_ROUND_LAST
  /* bias values to achieve proper rounding */
  _t1(inv_round, UInt)(data, size, 0, intprec - k);
#endif

  *stream = s;
  return (uint)(stream_rtell(&s) - offset);
}

/* decompress sequence of size unsigned integers */
static uint
_t1(decode_ints, UInt)(bitstream* restrict_ stream, uint maxbits, uint maxprec, UInt* restrict_ data, uint size)
{
  /* use fastest available decoder implementation */
  if (with_maxbits(maxbits, maxprec, size)) {
    /* rate constrained path: decode partial bit planes */
    if (size <= 64)
      return _t1(decode_few_ints, UInt)(stream, maxbits, maxprec, data, size); /* 1D, 2D, 3D blocks */
    else
      return _t1(decode_many_ints, UInt)(stream, maxbits, maxprec, data, size); /* 4D blocks */
  }
  else {
    /* variable-rate path: decode whole bit planes */
    if (size <= 64)
      return _t1(decode_few_ints_prec, UInt)(stream, maxprec, data, size); /* 1D, 2D, 3D blocks */
    else
      return _t1(decode_many_ints_prec, UInt)(stream, maxprec, data, size); /* 4D blocks */
  }
}

/* decode block of integers */
static uint
_t2(decode_block, Int, DIMS)(bitstream* stream, uint minbits, uint maxbits, uint maxprec, Int* iblock)
{
  uint bits;
  cache_align_(UInt ublock[BLOCK_SIZE]);
  /* decode integer coefficients */
#if DIMS == 1
  if (minbits == maxbits && maxbits <= 64)
    bits = _t1(decode_4_ints_inline, UInt)(stream, maxbits, maxprec, ublock);
  else
#endif
    bits = _t1(decode_ints, UInt)(stream, maxbits, maxprec, ublock, BLOCK_SIZE);
  /* read at least minbits bits */
  if (bits < minbits) {
    stream_skip(stream, minbits - bits);
    bits = minbits;
  }
  /* reorder unsigned coefficients and convert to signed integer */
  _t1(inv_order, Int)(ublock, iblock, PERM, BLOCK_SIZE);
  /* perform decorrelating transform */
  _t2(inv_xform, Int, DIMS)(iblock);
  return bits;
}
