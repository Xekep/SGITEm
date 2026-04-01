if(NOT DEFINED INPUT_PUBLIC_KEY_FILE OR
   NOT DEFINED INPUT_PRIVATE_KEY_FILE OR
   NOT DEFINED OUTPUT_PUBLIC_HEADER OR
   NOT DEFINED OUTPUT_KEYPAIR_HEADER)
    message(FATAL_ERROR "Activation key embedding arguments are incomplete")
endif()

if(NOT EXISTS "${INPUT_PUBLIC_KEY_FILE}")
    message(FATAL_ERROR "Missing activation public key file: ${INPUT_PUBLIC_KEY_FILE}")
endif()

if(NOT EXISTS "${INPUT_PRIVATE_KEY_FILE}")
    message(FATAL_ERROR "Missing activation private key file: ${INPUT_PRIVATE_KEY_FILE}")
endif()

file(READ "${INPUT_PUBLIC_KEY_FILE}" PUBLIC_KEY_RAW)
file(READ "${INPUT_PRIVATE_KEY_FILE}" PRIVATE_KEY_RAW)

string(REGEX REPLACE "[ \t\r\n]+" "" PUBLIC_KEY "${PUBLIC_KEY_RAW}")
string(REGEX REPLACE "[ \t\r\n]+" "" PRIVATE_KEY "${PRIVATE_KEY_RAW}")

if(PUBLIC_KEY STREQUAL "")
    message(FATAL_ERROR "Activation public key file is empty")
endif()

if(PRIVATE_KEY STREQUAL "")
    message(FATAL_ERROR "Activation private key file is empty")
endif()

get_filename_component(OUTPUT_PUBLIC_DIR "${OUTPUT_PUBLIC_HEADER}" DIRECTORY)
get_filename_component(OUTPUT_KEYPAIR_DIR "${OUTPUT_KEYPAIR_HEADER}" DIRECTORY)
file(MAKE_DIRECTORY "${OUTPUT_PUBLIC_DIR}")
file(MAKE_DIRECTORY "${OUTPUT_KEYPAIR_DIR}")

file(WRITE "${OUTPUT_PUBLIC_HEADER}" "#pragma once\n\nnamespace app::core::activationkeys\n{\ninline constexpr const char kActivationPublicKeyBase64[] = \"${PUBLIC_KEY}\";\n} // namespace app::core::activationkeys\n")

file(WRITE "${OUTPUT_KEYPAIR_HEADER}" "#pragma once\n\nnamespace app::keygen::activationkeys\n{\ninline constexpr const char kActivationPublicKeyBase64[] = \"${PUBLIC_KEY}\";\ninline constexpr const char kActivationPrivateKeyBase64[] = \"${PRIVATE_KEY}\";\n} // namespace app::keygen::activationkeys\n")
