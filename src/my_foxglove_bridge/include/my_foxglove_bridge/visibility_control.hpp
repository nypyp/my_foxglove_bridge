#pragma once

#if defined _WIN32 || defined __CYGWIN__
#ifdef __GNUC__
#define MY_FOXGLOVE_BRIDGE_EXPORT __attribute__((dllexport))
#define MY_FOXGLOVE_BRIDGE_IMPORT __attribute__((dllimport))
#else
#define MY_FOXGLOVE_BRIDGE_EXPORT __declspec(dllexport)
#define MY_FOXGLOVE_BRIDGE_IMPORT __declspec(dllimport)
#endif
#ifdef MY_FOXGLOVE_BRIDGE_BUILDING_LIBRARY
#define MY_FOXGLOVE_BRIDGE_PUBLIC MY_FOXGLOVE_BRIDGE_EXPORT
#else
#define MY_FOXGLOVE_BRIDGE_PUBLIC MY_FOXGLOVE_BRIDGE_IMPORT
#endif
#define MY_FOXGLOVE_BRIDGE_PUBLIC_TYPE MY_FOXGLOVE_BRIDGE_PUBLIC
#define MY_FOXGLOVE_BRIDGE_LOCAL
#else
#define MY_FOXGLOVE_BRIDGE_EXPORT __attribute__((visibility("default")))
#define MY_FOXGLOVE_BRIDGE_IMPORT
#if __GNUC__ >= 4
#define MY_FOXGLOVE_BRIDGE_PUBLIC __attribute__((visibility("default")))
#define MY_FOXGLOVE_BRIDGE_LOCAL __attribute__((visibility("hidden")))
#else
#define MY_FOXGLOVE_BRIDGE_PUBLIC
#define MY_FOXGLOVE_BRIDGE_LOCAL
#endif
#define MY_FOXGLOVE_BRIDGE_PUBLIC_TYPE
#endif
