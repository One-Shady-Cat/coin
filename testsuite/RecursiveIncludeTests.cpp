/**************************************************************************\
* Copyright (c) Kongsberg Oil & Gas Technologies AS
* All rights reserved.
*
* Redistribution and use in source and binary forms, with or without
* modification, are permitted provided that the following conditions are
* met:
*
* Redistributions of source code must retain the above copyright notice,
* this list of conditions and the following disclaimer.
*
* Redistributions in binary form must reproduce the above copyright
* notice, this list of conditions and the following disclaimer in the
* documentation and/or other materials provided with the distribution.
*
* Neither the name of the copyright holder nor the names of its
* contributors may be used to endorse or promote products derived from
* this software without specific prior written permission.
*
* THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
* "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
* LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
* A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
* HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
* SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
* LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
* DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
* THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
* (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
* OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
\**************************************************************************/

#include "CoinTest.h"

#include <cstdio>
#include <fstream>
#include <memory>

#include <Inventor/SoDB.h>
#include <Inventor/SoInput.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/scxml/ScXMLDocument.h>
#include <Inventor/scxml/ScXMLScxmlElt.h>
#include <Inventor/scxml/ScXMLStateElt.h>

#ifdef COIN_TEST_HAVE_VRML97
#include <Inventor/VRMLnodes/SoVRMLInline.h>
#endif // COIN_TEST_HAVE_VRML97

namespace {

class TemporaryInputFile {
public:
  TemporaryInputFile(const char * filename, const char * contents)
    : filename(filename), written(false)
  {
    std::ofstream stream(filename, std::ios::out | std::ios::trunc);
    stream << contents;
    this->written = stream.good();
  }

  ~TemporaryInputFile(void)
  {
    std::remove(this->filename);
  }

  const char * getFilename(void) const { return this->filename; }
  bool wasWritten(void) const { return this->written; }

private:
  const char * filename;
  bool written;
};

} // namespace

BOOST_AUTO_TEST_SUITE(RecursiveInclude_TestSuite)

#ifdef COIN_TEST_HAVE_VRML97

BOOST_AUTO_TEST_CASE(vrmlRecursiveInlineIsRejected)
{
  TemporaryInputFile scene("coin-recursive-inline.wrl",
    "#VRML V2.0 utf8\nInline { url \"./coin-recursive-inline.wrl\" }\n");
  BOOST_REQUIRE(scene.wasWritten());

  SoInput input;
  BOOST_REQUIRE(input.openFile(scene.getFilename()));
  SoSeparator * root = SoDB::readAll(&input);
  BOOST_REQUIRE(root != NULL);
  root->ref();

  BOOST_REQUIRE_EQUAL(root->getNumChildren(), 1);
  BOOST_REQUIRE(root->getChild(0)->isOfType(SoVRMLInline::getClassTypeId()));
  SoVRMLInline * inlineNode = static_cast<SoVRMLInline *>(root->getChild(0));
  BOOST_CHECK(inlineNode->getChildData() == NULL);

  root->unref();
}

BOOST_AUTO_TEST_CASE(vrmlAcyclicInlineStillLoads)
{
  TemporaryInputFile child("coin-inline-child.wrl",
    "#VRML V2.0 utf8\nShape { geometry Box { } }\n");
  TemporaryInputFile parent("coin-inline-parent.wrl",
    "#VRML V2.0 utf8\nInline { url \"coin-inline-child.wrl\" }\n");
  BOOST_REQUIRE(child.wasWritten());
  BOOST_REQUIRE(parent.wasWritten());

  SoInput input;
  BOOST_REQUIRE(input.openFile(parent.getFilename()));
  SoSeparator * root = SoDB::readAll(&input);
  BOOST_REQUIRE(root != NULL);
  root->ref();

  BOOST_REQUIRE_EQUAL(root->getNumChildren(), 1);
  BOOST_REQUIRE(root->getChild(0)->isOfType(SoVRMLInline::getClassTypeId()));
  SoVRMLInline * inlineNode = static_cast<SoVRMLInline *>(root->getChild(0));
  BOOST_CHECK(inlineNode->getChildData() != NULL);

  root->unref();
}

#endif // COIN_TEST_HAVE_VRML97

BOOST_AUTO_TEST_CASE(scxmlRecursiveStateSourceIsRejected)
{
  TemporaryInputFile document("coin-recursive-state.scxml",
    "<scxml version=\"1.0\" profile=\"minimum\" initial=\"outer\">"
    "<state id=\"outer\" src=\"./coin-recursive-state.scxml\"/>"
    "</scxml>");
  BOOST_REQUIRE(document.wasWritten());

  std::unique_ptr<ScXMLDocument> parsed(
    ScXMLDocument::readFile(document.getFilename()));
  BOOST_REQUIRE(parsed.get() != NULL);
  BOOST_REQUIRE_EQUAL(parsed->getRoot()->getNumStates(), 1);
  BOOST_CHECK_EQUAL(parsed->getRoot()->getState(0)->getNumStates(), 0);
}

BOOST_AUTO_TEST_CASE(scxmlAcyclicStateSourceStillLoads)
{
  TemporaryInputFile child("coin-state-child.scxml",
    "<scxml version=\"1.0\" profile=\"minimum\" initial=\"child\">"
    "<state id=\"child\"/>"
    "</scxml>");
  TemporaryInputFile parent("coin-state-parent.scxml",
    "<scxml version=\"1.0\" profile=\"minimum\" initial=\"outer\">"
    "<state id=\"outer\" src=\"coin-state-child.scxml\"/>"
    "</scxml>");
  BOOST_REQUIRE(child.wasWritten());
  BOOST_REQUIRE(parent.wasWritten());

  std::unique_ptr<ScXMLDocument> parsed(
    ScXMLDocument::readFile(parent.getFilename()));
  BOOST_REQUIRE(parsed.get() != NULL);
  BOOST_REQUIRE_EQUAL(parsed->getRoot()->getNumStates(), 1);
  BOOST_CHECK_EQUAL(parsed->getRoot()->getState(0)->getNumStates(), 1);
}

BOOST_AUTO_TEST_SUITE_END()
