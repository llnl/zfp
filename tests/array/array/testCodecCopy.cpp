// tests for deep copies of zfp codecs, which compressed arrays perform on
// copy construction and assignment
#include "zfp/array3.hpp"
#include "zfp/constarray3.hpp"
using namespace zfp;

#include "gtest/gtest.h"

#include <vector>

namespace {

class TestCodec : public zfp::codec::zfp3<double> {
public:
  const zfp_stream* zfp_stream_pointer() const { return stream; }
  const bitstream* bit_stream_pointer() const { return zfp_stream_bit_stream(stream); }
};

}

TEST(CodecCopy, given_codec_when_assigned_then_existingStreamReusedNotLeaked)
{
  TestCodec a;
  a.set_rate(12, true);
  TestCodec b;
  const zfp_stream* stream = b.zfp_stream_pointer();

  b = a;

  // the target's zfp_stream must be reused (or freed), not replaced by a
  // newly allocated one while the old one is leaked
  EXPECT_EQ(stream, b.zfp_stream_pointer());
  EXPECT_NE(a.zfp_stream_pointer(), b.zfp_stream_pointer());
  EXPECT_EQ(a.mode(), b.mode());
  EXPECT_EQ(a.rate(), b.rate());
  EXPECT_EQ(0, b.bit_stream_pointer());
}

TEST(CodecCopy, given_codecWithOpenBitStream_when_assigned_then_bitStreamClosed)
{
  std::vector<uint64> buffer(16);
  TestCodec a;
  a.set_precision(20);
  TestCodec b;
  b.open(&buffer[0], buffer.size() * sizeof(uint64));
  ASSERT_NE((const bitstream*)0, b.bit_stream_pointer());

  b = a;

  EXPECT_EQ(0, b.bit_stream_pointer());
  EXPECT_EQ(20u, b.precision());
}

TEST(CodecCopy, given_array_when_copiedAndAssigned_then_valuesPreserved)
{
  const size_t n = 9;
  std::vector<double> data(n * n * n);
  for (size_t i = 0; i < data.size(); i++)
    data[i] = 0.5 * double(i % 17) - 3;

  array3d a(n, n, n, 16.0, &data[0]);
  array3d b(a);
  array3d c(4, 4, 4, 8.0);
  c = a;

  std::vector<double> va(data.size()), vb(data.size()), vc(data.size());
  a.get(&va[0]);
  b.get(&vb[0]);
  c.get(&vc[0]);
  EXPECT_EQ(va, vb);
  EXPECT_EQ(va, vc);

  const_array3d d(n, n, n, zfp_config_precision(24), &data[0]);
  const_array3d e(d);
  const_array3d f;
  f = d;
  std::vector<double> vd(data.size()), ve(data.size()), vf(data.size());
  d.get(&vd[0]);
  e.get(&ve[0]);
  f.get(&vf[0]);
  EXPECT_EQ(vd, ve);
  EXPECT_EQ(vd, vf);
}
