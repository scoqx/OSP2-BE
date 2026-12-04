#ifndef BEUI_TRAITS_H
#define BEUI_TRAITS_H

typedef enum {
	BEUI_TRAIT_NONE,
	BEUI_TRAIT_VALUE_ALIAS,
	BEUI_TRAIT_VALUE_UNITS
} beuiSettingsExtraTraitType;

typedef struct {
	const char* value;
	const char* alias;
} beuiTraitAlias_t;

typedef struct {
	float quantity;
	const char* name;
} beuiTraitUnits_t;

typedef struct {
	beuiSettingsExtraTraitType type;
	void *data;
} beuiSettingExtraTraits_t;

#endif