// tests for the two-way skew-associative cache used by compressed arrays;
// enable it here regardless of the ZFP_WITH_CACHE_TWOWAY build option
#ifndef ZFP_WITH_CACHE_TWOWAY
  #define ZFP_WITH_CACHE_TWOWAY
#endif

#include "zfp/array2.hpp"
#include "zfp/internal/array/cache.hpp"
using namespace zfp;

#include "gtest/gtest.h"

#include <vector>

namespace {

struct Line {
  double a[16];
};

class TestCache : public zfp::internal::Cache<Line> {
public:
  TestCache(uint lines) : zfp::internal::Cache<Line>(lines) {}
  uint primary_slot(Index x) const { return primary(x); }
  uint secondary_slot(Index x) const { return secondary(x); }
};

}

TEST(CacheTwoWay, given_lineInSecondarySlot_when_lookupForWrite_then_onlyThatLineMarkedDirty)
{
  TestCache cache(4);

  // find a line index whose primary and secondary slots differ
  TestCache::Index x = 1;
  while (cache.primary_slot(x) == cache.secondary_slot(x))
    x++;

  // on a miss with an unused secondary slot, the line goes to the secondary slot
  Line* p = 0;
  TestCache::Tag t = cache.access(p, x, false);
  EXPECT_FALSE(t.used());

  // a write lookup hits the secondary slot and must mark that line dirty
  Line* q = cache.lookup(x, true);
  ASSERT_EQ(p, q);

  size_t used = 0;
  for (TestCache::const_iterator it = cache.first(); it; it++) {
    used++;
    EXPECT_EQ(x, it->tag.index());
    EXPECT_TRUE(it->tag.dirty());
  }
  EXPECT_EQ(1u, used);
}

TEST(CacheTwoWay, given_cachedBlock_when_setArrayAndFlush_then_newValuesPersist)
{
  const size_t nx = 16;
  const size_t ny = 16;

  for (size_t b = 0; b < 16; b++) {
    // small cache so that blocks map to distinct primary and secondary slots
    array2d a(nx, ny, 64.0, 0, 4 * 16 * sizeof(double));
    std::vector<double> v(nx * ny, 0.0);
    std::vector<double> w(nx * ny, -1.0);
    a.set(&v[0]);

    // read one value so that block b is cached
    double unused = a(4 * (b % 4), 4 * (b / 4));
    (void)unused;

    // overwrite whole array (write-no-allocate updates cached block in place)
    for (size_t k = 0; k < nx * ny; k++)
      v[k] = double(k + 1);
    a.set(&v[0]);

    // write back cached blocks, then read compressed data back
    a.flush_cache();
    a.clear_cache();
    a.get(&w[0]);

    for (size_t k = 0; k < nx * ny; k++)
      ASSERT_EQ(v[k], w[k]) << "block " << b << " index " << k;
  }
}
