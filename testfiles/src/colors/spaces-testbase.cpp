// SPDX-License-Identifier: GPL-2.0-or-later

#include "spaces-testbase.h"

TEST_P(fromString, hasValues)
{
    in test = GetParam();
    auto color = Color::parse(test.val);
    ASSERT_TRUE(color);
    auto scope = test.enable_scope();
    EXPECT_TRUE(VectorIsNear(color->getValues(), test.out, 0.001));
}

TEST_P(fromString, hasRGBA)
{
    in test = GetParam();
    auto scope = test.enable_scope();
    auto color = Color::parse(test.val);
    ASSERT_TRUE(color);
    EXPECT_EQ(Hex(color->toRGBA(true)), Hex(test.rgba));
}

TEST_P(badColorString, returnsNone)
{
    EXPECT_FALSE(Color::parse(GetParam()));
}

TEST_P(toString, hasValue)
{
    out test = GetParam();
    auto scope = test.enable_scope();
    testSpaceName(test.space);
    EXPECT_EQ(Color(test.space, test.val).toString(test.opacity), test.out);
}

TEST_P(convertColorSpace, copy)
{
    auto test = GetParam();
    auto scope = test.enable_scope();
    testSpaceName(test.space_in);
    testSpaceName(test.space_out);
    EXPECT_TRUE(test.forward_test(false)) << " " << (int)test.space_in << " copy to " << (int)test.space_out;
    if (test.both_directions) {
        EXPECT_TRUE(test.backward_test(false)) << " " << (int)test.space_in << " copy from " << (int)test.space_out;
    }
}

TEST_P(convertColorSpace, inPlace)
{
    auto test = GetParam();
    auto scope = test.enable_scope();
    testSpaceName(test.space_in);
    testSpaceName(test.space_out);
    EXPECT_TRUE(test.forward_test(true)) << " in place " << (int)test.space_in << " to " << (int)test.space_out;
    if (test.both_directions) {
        EXPECT_TRUE(test.backward_test(true)) << " in place " << (int)test.space_in << " from " << (int)test.space_out;
    }
}

TEST_P(normalize, values)
{
    inb test = GetParam();
    testSpaceName(test.space_in);
    auto color = Color(test.space_in, test.in);
    color.normalize();
    auto scope = test.enable_scope();
    EXPECT_TRUE(VectorIsNear(color.getValues(), test.out, 0.001));
}
