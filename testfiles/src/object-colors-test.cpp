// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Test the Object Colors Extraction and Data Population  functionality of Recolor Art Widget
 *
 * Authors:
 *   Fatma Omara <ftomara647@gmail.com>
 *
 * Copyright (C) 2025 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#include "src/object-colors.h"

#include <doc-per-case-test.h>
#include <gtest/gtest.h>

#include "object/sp-defs.h"
#include "object/sp-gradient.h"
#include "object/sp-object.h"
#include "object/sp-stop.h"
#include "src/colors/color.h"
#include "src/document.h"
#include "xml/node.h"
#include "xml/repr.h"
#include "ui/widget/ink-color-wheel.h"

using namespace Inkscape;

class ObjectColorSetFixture : public DocPerCaseTest
{
protected:
    std::shared_ptr<ObjectColorSet> set;
    SPDocument *document;
    ColorsExtractor extractor;
    std::unique_ptr<Inkscape::UI::Widget::MultiMarkerWheel> wheel;
    std::vector<SPObject *> Vector;
    std::vector<Inkscape::XML::Node *> nodes;

    ObjectColorSetFixture()
        : set(std::make_shared<ObjectColorSet>())
        , extractor(set)
    {
        gtk_init();
        DocPerCaseTest::SetUp();
        document = _doc.get();
        Vector = std::vector<SPObject *>(6);
        nodes = std::vector<Inkscape::XML::Node *>(6);
        setUpDoc();
        extractor.collectColors(Vector);
        wheel = std::make_unique<Inkscape::UI::Widget::MultiMarkerWheel>();
    }

    void setUpDoc()
    {
        Inkscape::XML::Document *xml_doc = document->getReprDoc();
        ASSERT_NE(xml_doc, nullptr);

        Inkscape::XML::Node *grad_node = xml_doc->createElement("svg:linearGradient");
        grad_node->setAttribute("id", "test-gradient");

        Inkscape::XML::Node *stop1_node = xml_doc->createElement("svg:stop");
        stop1_node->setAttribute("offset", "0");
        stop1_node->setAttribute("stop-color", "#ffA000ff");
        stop1_node->setAttribute("stop-opacity", "1");
        grad_node->appendChild(stop1_node);

        Inkscape::XML::Node *stop2_node = xml_doc->createElement("svg:stop");
        stop2_node->setAttribute("offset", "1");
        stop2_node->setAttribute("stop-color", "#00ffffff");
        stop2_node->setAttribute("stop-opacity", "1");
        grad_node->appendChild(stop2_node);

        for (int i = 0; i < 6; i++) {
            Inkscape::XML::Node *rect = xml_doc->createElement("svg:rect");
            nodes[i] = rect;
        }

        nodes[0]->setAttribute("fill", "#ffff00ff");
        nodes[0]->setAttribute("stroke", "#6c7ad2ff");
        nodes[1]->setAttribute("fill", "#6c7ad2ff");
        nodes[1]->setAttribute("stroke", "#ffff00ff");
        nodes[2]->setAttribute("fill", "#ff00d4ff");
        nodes[2]->setAttribute("stroke", "#ff00d4ff");
        nodes[3]->setAttribute("fill", "#ff0000ff");
        nodes[3]->setAttribute("stroke", "#ff70ffff");
        nodes[4]->setAttribute("fill", "#00ff00ff");
        nodes[4]->setAttribute("stroke", "#ba6cd2ff");
        nodes[5]->setAttribute("fill", "url(#test-gradient)");

        document->getDefs()->getRepr()->appendChild(grad_node);

        for (int i = 0; i < 6; i++) {
            document->getDefs()->getRepr()->appendChild(nodes[i]);
        }

        for (int i = 0; i < 6; i++) {
            Vector[i] = dynamic_cast<SPObject *>(document->getObjectByRepr(nodes[i]));
        }
    }
};

TEST_F(ObjectColorSetFixture, HandleEmptyObjects)
{
    set->clearData();
    std::vector<SPObject *> empty_vector;
    extractor.collectColors(empty_vector);
    EXPECT_TRUE(set->isSelectedColorsEmpty());
}

TEST_F(ObjectColorSetFixture, HandleNullObjects)
{
    set->clearData();
    std::vector<SPObject *> null_vector{nullptr};
    extractor.collectColors(null_vector);
    EXPECT_TRUE(set->isSelectedColorsEmpty());
}

TEST_F(ObjectColorSetFixture, PopulateAndFindColor)
{
    EXPECT_FALSE(set->isSelectedColorsEmpty());
    EXPECT_FALSE(set->isGradientStopsEmpty());
    EXPECT_EQ(set->getColors().size(), 9);

    auto key = Color(0xffff00ff).toRGBA();
    EXPECT_TRUE(set->findSelectedColor(key));

    EXPECT_EQ(set->getColorIndex(key), 0);
    EXPECT_EQ(set->getColor(0).value().toRGBA(), key);

    auto false_key = Color(0x000000ff).toRGBA();
    EXPECT_FALSE(set->findSelectedColor(false_key));
    EXPECT_EQ(set->getColorIndex(false_key), -1);
}

TEST_F(ObjectColorSetFixture, ClearData)
{
    EXPECT_EQ(set->getColors().size(), 9);
    set->clearData();
    EXPECT_TRUE(set->isSelectedColorsEmpty());
    EXPECT_TRUE(set->isGradientStopsEmpty());
    EXPECT_TRUE(set->isColorWheelColorsMapEmpty());
    EXPECT_TRUE(set->isColorsEmpty());
}

TEST_F(ObjectColorSetFixture, SetAndGetSelectedColors)
{
    Colors::Color new_color(0xff00ffff);
    auto key = Color(0xffff00ff).toRGBA();
    set->setSelectedNewColor(key, new_color);
    EXPECT_EQ(set->getSelectedNewColor(key).value().toRGBA(), new_color.toRGBA());
}

TEST_F(ObjectColorSetFixture, SetSelectedNewColors)
{
    std::vector<Color> colors{Color(Space::Type::CMYK, {0.1, 0.8, 0.0, 0.0}),
                              Color(0xff0000ff),
                              Color(0x00ff00ff),
                              Color(0x0000ffff),
                              Color(0x7e1a9cff),
                              Color(Space::Type::HSLUV, {120.0, 100.0, 50.0}),
                              Color(Space::Type::HSL, {0.33, 1.0, 0.5}),
                              Color(Space::Type::HSV, {0.66, 1.0, 1.0}),
                              Color(Space::Type::LAB, {60.0, -40.0, 30.0})};
    set->setSelectedNewColor(colors);
    std::vector<uint32_t> new_colors;
    for (auto [key, value] : set->getSelectedColorsMap()) {
        new_colors.push_back(value.second.value().new_color.toRGBA());
    }
    std::vector<uint32_t> color{
                                Color(Space::Type::CMYK, {0.1, 0.8, 0.0, 0.0}).toRGBA(),
                                Color(0xff0000ff).toRGBA(),
                                Color(0x00ff00ff).toRGBA(),
                                Color(0x0000ffff).toRGBA(),
                                Color(0x7e1a9cff).toRGBA(),
                                Color(Space::Type::HSLUV, {120.0, 100.0, 50.0}).toRGBA(),
                                Color(Space::Type::HSL, {0.33, 1.0, 0.5}).toRGBA(),
                                Color(Space::Type::HSV, {0.66, 1.0, 1.0}).toRGBA(),
                                Color(Space::Type::LAB, {60.0, -40.0, 30.0}).toRGBA()};
    sort(color.begin(), color.end());
    sort(new_colors.begin(), new_colors.end());
    EXPECT_EQ(color, new_colors);

    set->convertToRecoloredColors();
    EXPECT_EQ(Vector[0]->style->fill.getColor().toRGBA(), Color(Space::Type::CMYK, {0.1, 0.8, 0.0, 0.0}).toRGBA());
    char const *style1 = nodes[0]->attribute("style");
    EXPECT_NE(strstr(style1, "fill:device-cmyk(0.1 0.8 0 0)"), nullptr);

    // test reseting just object color without reseting it in the map for livepreview purposes 
    set->revertToOriginalColors(false);
    EXPECT_EQ(Vector[0]->style->fill.getColor().toRGBA(), Color(0xffff00ff).toRGBA());
    char const *style2 = nodes[0]->attribute("style");
    EXPECT_NE(strstr(style2, "fill:#ffff00ff"), nullptr);
    auto map1 = set->getSelectedColorsMap();
    auto value1 = map1[Color(0xffff00ff).toRGBA()].second.value().new_color.toRGBA();
    EXPECT_NE(value1 , Color(0xffff00ff).toRGBA());

    // test with resetting map entry for reset button
    set->revertToOriginalColors(true);
    auto map2 = set->getSelectedColorsMap();
    auto value2 = map2[Color(0xffff00ff).toRGBA()].second.value().new_color.toRGBA();
    EXPECT_EQ(value2 , Color(0xffff00ff).toRGBA());

}

TEST_F(ObjectColorSetFixture, ChangeObjectsColors)
{
    EXPECT_FALSE(set->isSelectedColorsEmpty());

    EXPECT_FALSE(set->isGradientStopsEmpty());
    EXPECT_EQ(set->getColors().size(), 9);

    set->applyNewColorToSelection(Color(0xffff00ff).toRGBA(), Color(0x7e1a9cff));
    EXPECT_EQ(Vector[0]->style->fill.getColor().toRGBA(), Color(0x7e1a9cff).toRGBA());
    EXPECT_EQ(Vector[1]->style->stroke.getColor().toRGBA(), Color(0x7e1a9cff).toRGBA());

    char const *style1 = nodes[0]->attribute("style");
    char const *style2 = nodes[1]->attribute("style");
    EXPECT_NE(strstr(style1, "fill:#7e1a9cff"), nullptr);
    EXPECT_NE(strstr(style2, "stroke:#7e1a9cff"), nullptr);
}

TEST_F(ObjectColorSetFixture, HandleLargeColorSets)
{
    set->clearData();
    Inkscape::XML::Document *xml_doc = document->getReprDoc();
    std::vector<SPObject *> large_vector;
    
    for (int i = 0; i < 100000; ++i) {
        Inkscape::XML::Node *rect = xml_doc->createElement("svg:rect");
        char color_str[16];
        snprintf(color_str, sizeof(color_str), "#%06xff", i % 0xFFFFFF);
        rect->setAttribute("fill", color_str);
        
        document->getDefs()->getRepr()->appendChild(rect);
        large_vector.push_back(document->getObjectByRepr(rect));
    }
    
    extractor.collectColors(large_vector);
    EXPECT_EQ(set->getColors().size(), 100000);
}

TEST_F(ObjectColorSetFixture, TestColorIndexBoundaryConditions)
{
    EXPECT_EQ(set->getColor(-1), std::nullopt);
    EXPECT_EQ(set->getColor(set->getColors().size()), std::nullopt);
    EXPECT_EQ(set->getColorIndex(0x99999999), -1);
}

TEST_F(ObjectColorSetFixture, TestColorApplicationFailure)
{
    auto false_key = Color(0x99999999).toRGBA();
    EXPECT_FALSE(set->applyNewColorToSelection(false_key, Color(0xff0000ff)));
}

TEST_F(ObjectColorSetFixture, TestColorWheelBasics)
{
    EXPECT_TRUE(wheel->getColors().empty());
    EXPECT_EQ(wheel->getActiveIndex(), -1);

    EXPECT_TRUE(wheel->setColor(set->getColors()));
    EXPECT_EQ(wheel->getColors().size(), 9);
    EXPECT_EQ(wheel->getActiveIndex(), 0);
}

TEST_F(ObjectColorSetFixture, TestColorWheelActiveIndex)
{
    wheel->setColor(set->getColors());
    EXPECT_TRUE(wheel->setActiveIndex(8));
    EXPECT_EQ(wheel->getActiveIndex(), 8);

    EXPECT_FALSE(wheel->setActiveIndex(-1));
    EXPECT_FALSE(wheel->setActiveIndex(99));
    EXPECT_EQ(wheel->getActiveIndex(), 8);
}

TEST_F(ObjectColorSetFixture,TestColorWheelLightnessAndSaturation)
{
    wheel->setColor(set->getColors());
    wheel->setLightness(90);
    EXPECT_EQ(wheel->getColor()[2], 0.9);

    wheel->setSaturation(40);
    EXPECT_EQ(wheel->getColor()[1], 0.4);

    auto color = Color(0xffffffff);
    EXPECT_TRUE(wheel->changeColor(8, color));
    EXPECT_TRUE(wheel->setActiveIndex(8));
    EXPECT_NE(wheel->getColor().toRGBA(), set->getColor(8).value().toRGBA()); // synchronization between the 2 vectors isn't applied in the test
    EXPECT_EQ(wheel->getColor().toRGBA(), color.toRGBA()); 

}

TEST_F(ObjectColorSetFixture, TestColorWheelHueLocking)
{
    wheel->toggleHueLock(true);
    EXPECT_EQ(wheel->getHueLock(), true);

    wheel->setLightness(50);
    wheel->setSaturation(83);
    for (auto color : wheel->getColors()) {
        EXPECT_EQ(color[2], 0.5);
        EXPECT_EQ(color[1], 0.83);
    }
}