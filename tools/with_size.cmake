# SPDX-License-Identifier: Apache-2.0
# Append "const size_t <NAME>_size" to a baked C file
file(READ ${IN} body)
file(WRITE ${OUT} "#include <stddef.h>\n${body}const size_t ${NAME}_size = sizeof ${NAME};\n")
