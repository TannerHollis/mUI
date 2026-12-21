# SPDX-License-Identifier: Apache-2.0
# Fails if a relative link in a Markdown file doesn't resolve: the file that it
# points at doesn't exist, or its #anchor matches no heading in that file. It
# checks `[text](target)` links and `src="target"` attributes. It skips web
# addresses, and links inside ``` code fences, which are examples. It also skips
# a title after the target, and a src attribute inside `inline code`.
#
# An anchor is spelled the way GitHub spells it: the heading in lower case,
# punctuation removed except hyphens and underscores, each space as a hyphen,
# and -1, -2 added to a heading that repeats. Headings inside code fences don't
# count. tests/test_docs.cpp in mUI-Studio uses the same rule for the Studio pages.
#
# Run with -P and these variables:
#   ROOT   the repository folder
#   FILES  the Markdown files or folders to check, relative to ROOT, separated
#          by commas. Every .md file directly in a folder is checked.
# For example:
#   cmake -DROOT=. -DFILES=README.md,docs -P tests/check_links.cmake
cmake_minimum_required(VERSION 3.16)
get_filename_component(ROOT "${ROOT}" ABSOLUTE)
string(REPLACE "," ";" entries "${FILES}")
set(pages "")
foreach(entry ${entries})
    if(IS_DIRECTORY ${ROOT}/${entry})
        file(GLOB found ${ROOT}/${entry}/*.md)
        list(APPEND pages ${found})
    elseif(EXISTS ${ROOT}/${entry})
        list(APPEND pages ${ROOT}/${entry})
    else()
        message(FATAL_ERROR "check_links: ${entry} doesn't exist")
    endif()
endforeach()

# Sets <out> to the lines of <text> that are outside code fences, as a list.
# The caller removes the characters that CMake lists treat as special first.
function(prose_lines text out)
    string(REPLACE "\r" "" text "${text}")
    string(REPLACE "\n" ";" lines "${text}")
    set(kept "")
    set(fenced 0)
    foreach(line ${lines})
        string(STRIP "${line}" trimmed)
        if(trimmed MATCHES "^```")
            if(fenced)
                set(fenced 0)
            else()
                set(fenced 1)
            endif()
        elseif(NOT fenced)
            list(APPEND kept "${line}")
        endif()
    endforeach()
    set(${out} "${kept}" PARENT_SCOPE)
endfunction()

# Sets <out> to the list of anchors that the headings of a Markdown file make.
function(anchors_of path out)
    file(READ ${path} text)
    # Brackets, semicolons, and backslashes are punctuation, which an anchor
    # drops, so remove them before CMake reads the text as a list.
    string(REGEX REPLACE "[][;\\\\]" "" text "${text}")
    prose_lines("${text}" lines)
    set(anchors "")
    set(slugs "")
    foreach(line ${lines})
        if(NOT line MATCHES "^#")
            continue()
        endif()
        string(REGEX REPLACE "^#+[ \t]*" "" title "${line}")
        # Older versions of CMake refuse a pattern that matches nothing.
        string(STRIP "${title}" title)
        string(REGEX REPLACE "[ \t]+#+$" "" title "${title}")
        string(TOLOWER "${title}" slug)
        string(REGEX REPLACE "[\t!\"#$%&'()*+,./:<=>?@^`{|}~]" "" slug "${slug}")
        string(REPLACE " " "-" slug "${slug}")
        # A heading that repeats gets -1, -2, and so on.
        set(n 0)
        foreach(s ${slugs})
            if(s STREQUAL slug)
                math(EXPR n "${n} + 1")
            endif()
        endforeach()
        list(APPEND slugs "${slug}")
        if(n GREATER 0)
            set(slug "${slug}-${n}")
        endif()
        list(APPEND anchors "${slug}")
    endforeach()
    set(${out} "${anchors}" PARENT_SCOPE)
endfunction()

set(broken 0)
set(checked 0)
set(anchors_checked 0)
foreach(page ${pages})
    get_filename_component(dir ${page} DIRECTORY)
    file(RELATIVE_PATH shown ${ROOT} ${page})
    file(READ ${page} text)
    # Mark each link, and then remove the characters that CMake lists treat
    # as special.
    string(REGEX REPLACE "`[^`\n]*src=\"[^`\n]*`" "" text "${text}")
    string(REPLACE "](" "\n@LINK(" text "${text}")
    string(REPLACE "src=\"" "\n@SRC(" text "${text}")
    string(REGEX REPLACE "[][;\\\\]" " " text "${text}")
    prose_lines("${text}" lines)
    string(REPLACE ";" "\n" text "${lines}")
    string(REGEX MATCHALL "@(LINK\\([^)\n]+\\)|SRC\\([^\"\n]+\")" links "${text}")
    foreach(link ${links})
        string(REGEX REPLACE "^@(LINK|SRC)\\(" "" target "${link}")
        string(REGEX REPLACE "[)\"]$" "" target "${target}")
        string(REGEX REPLACE "[ \t]+\".*$" "" target "${target}")
        string(STRIP "${target}" target)
        if(target STREQUAL "" OR target MATCHES "^[a-zA-Z][a-zA-Z0-9+.-]*:")
            continue()
        endif()
        set(anchor "")
        if(target MATCHES "#(.*)$")
            set(anchor "${CMAKE_MATCH_1}")
        endif()
        string(REGEX REPLACE "#.*$" "" file "${target}")
        if(file STREQUAL "")
            set(dest ${page})
        else()
            set(dest ${dir}/${file})
        endif()
        math(EXPR checked "${checked} + 1")
        if(NOT EXISTS ${dest})
            message(SEND_ERROR "${shown}: the link to ${target} doesn't resolve")
            math(EXPR broken "${broken} + 1")
        elseif(NOT anchor STREQUAL "")
            math(EXPR anchors_checked "${anchors_checked} + 1")
            if(NOT dest MATCHES "\\.md$")
                message(SEND_ERROR "${shown}: the anchor in ${target} is in a file that isn't Markdown")
                math(EXPR broken "${broken} + 1")
            else()
                anchors_of(${dest} anchors)
                if(NOT anchor IN_LIST anchors)
                    get_filename_component(dest_name ${dest} NAME)
                    message(SEND_ERROR "${shown}: ${dest_name} has no heading that makes the anchor #${anchor}")
                    math(EXPR broken "${broken} + 1")
                endif()
            endif()
        endif()
    endforeach()
endforeach()

list(LENGTH pages count)
message(STATUS "check_links: ${checked} links in ${count} files, ${anchors_checked} with an anchor, ${broken} broken")
if(broken GREATER 0)
    message(FATAL_ERROR "check_links: fix the links above")
endif()
