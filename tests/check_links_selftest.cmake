# SPDX-License-Identifier: Apache-2.0
# Checks check_links.cmake itself: it accepts a sample page whose links and
# anchors are right, and it reports a missing file and a bad anchor. The
# headings are the ones that tests/test_docs.cpp in mUI-Studio uses for the same rule.
#
#   cmake -DWORK=<folder> -P tests/check_links_selftest.cmake

if(NOT DEFINED WORK)
    message(FATAL_ERROR "check_links_selftest: set WORK")
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

file(WRITE "${WORK}/other.md"
"# Title
## Style a document
### `button`
## Tabs, dialogs, and the keyboard
## Again
## Again
## Snake_case and hy-phens ##
```
# not a heading
[not a link](missing.md)
```
")

# Runs the checker on one page. Sets rc and err in the caller.
function(check page)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DROOT=${WORK}" "-DFILES=${page}"
        -P "${CMAKE_CURRENT_LIST_DIR}/check_links.cmake"
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    set(rc "${rc}" PARENT_SCOPE)
    set(err "${out}${err}" PARENT_SCOPE)
endfunction()

file(WRITE "${WORK}/good.md"
"# Good page
[a](other.md) [b](other.md#title) [c](other.md#style-a-document) [d](other.md#button)
[e](other.md#tabs-dialogs-and-the-keyboard) [f](other.md#again) [g](other.md#again-1)
[h](other.md#snake_case-and-hy-phens) [i](#good-page) [web](https://example.com/#x)
![j](other.md \"A title\") and `<image src=\"logo\"/>` in code
")
check(good.md)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "check_links_selftest: a good page failed: ${err}")
endif()
if(NOT err MATCHES "10 links in 1 files, 8 with an anchor, 0 broken")
    message(FATAL_ERROR "check_links_selftest: unexpected counts: ${err}")
endif()

# Each bad link must fail the check with a message that names it.
function(expect_broken link expected)
    file(WRITE "${WORK}/bad.md" "# Bad page\nSee [this](${link}).\n")
    check(bad.md)
    if(rc EQUAL 0)
        message(FATAL_ERROR "check_links_selftest: the check accepted ${link}")
    endif()
    string(FIND "${err}" "${expected}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "check_links_selftest: expected \"${expected}\", got: ${err}")
    endif()
endfunction()

expect_broken("other.md#no-such-heading" "other.md has no heading that makes the anchor #no-such-heading")
expect_broken("other.md#Title" "has no heading that makes the anchor #Title")
expect_broken("other.md#again-2" "has no heading that makes the anchor #again-2")
expect_broken("other.md#not-a-heading" "has no heading that makes the anchor #not-a-heading")
expect_broken("#missing" "bad.md has no heading that makes the anchor #missing")
expect_broken("missing.md#title" "the link to missing.md#title doesn't resolve")
expect_broken("missing.png \"A title\"" "the link to missing.png doesn't resolve")

message(STATUS "check_links_selftest: 1 good page accepted, 7 bad links reported")
