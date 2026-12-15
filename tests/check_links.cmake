# Fails if a relative link in a Markdown file points at a file that doesn't
# exist. It checks `[text](target)` links and `src="target"` attributes, and it
# skips web addresses and links to a heading in the same file. It doesn't check
# that a heading exists. Run with -P and these variables:
#   ROOT   the repository folder
#   FILES  the Markdown files or folders to check, relative to ROOT, separated
#          by commas. Every .md file directly in a folder is checked.
# For example:
#   cmake -DROOT=. -DFILES=README.md,docs -P tests/check_links.cmake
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

set(broken 0)
set(checked 0)
foreach(page ${pages})
    get_filename_component(dir ${page} DIRECTORY)
    file(READ ${page} text)
    # Mark each link, and then remove the characters that CMake lists treat
    # as special.
    string(REPLACE "](" "\n@LINK(" text "${text}")
    string(REPLACE "src=\"" "\n@SRC(" text "${text}")
    string(REGEX REPLACE "[][;]" " " text "${text}")
    string(REGEX MATCHALL "@(LINK\\([^)\n]+\\)|SRC\\([^\"\n]+\")" links "${text}")
    foreach(link ${links})
        string(REGEX REPLACE "^@(LINK|SRC)\\(" "" target "${link}")
        string(REGEX REPLACE "[)\"]$" "" target "${target}")
        string(REGEX REPLACE "#.*$" "" target "${target}")
        string(STRIP "${target}" target)
        if(target STREQUAL "" OR target MATCHES "^[a-zA-Z][a-zA-Z0-9+.-]*:")
            continue()
        endif()
        math(EXPR checked "${checked} + 1")
        if(NOT EXISTS ${dir}/${target})
            file(RELATIVE_PATH shown ${ROOT} ${page})
            message(SEND_ERROR "${shown}: the link to ${target} doesn't resolve")
            math(EXPR broken "${broken} + 1")
        endif()
    endforeach()
endforeach()

list(LENGTH pages count)
message(STATUS "check_links: ${checked} links in ${count} files, ${broken} broken")
if(broken GREATER 0)
    message(FATAL_ERROR "check_links: fix the links above")
endif()
