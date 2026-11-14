// Usa include/secrets.h si existe; si no, los valores vacíos del ejemplo (el firmware funciona solo por serial).
#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "No existe include/secrets.h: compilando sin WiFi ni Firebase. Copia secrets.example.h como secrets.h."
#include "secrets.example.h"
#endif
