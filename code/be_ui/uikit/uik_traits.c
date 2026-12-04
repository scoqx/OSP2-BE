#include "uikit.h"
#include "../../qcommon/qcommon.h"

const char* UIK_Traits_AliasFor(const beuiSettingExtraTraits_t* traits, const char* value) {
  const beuiSettingExtraTraits_t* trait;
  const beuiTraitAlias_t* alias;

  if (!traits) return NULL;

  for (trait = traits; trait->type && trait->data; ++trait) {
    if (trait->type != BEUI_TRAIT_VALUE_ALIAS) continue;

    alias = trait->data;

    if (!Q_stricmp(alias->value, value)) {
      return alias->alias;
    }
  }

  return NULL;
}

const char* UIK_Traits_UnitsFor(const beuiSettingExtraTraits_t* traits, float value, float *prettyValue, float *unitsQuantity) {
  const beuiSettingExtraTraits_t* trait;
  const beuiTraitUnits_t* unit;
  const char* lastUnit = NULL;
  float prettyValueCandidate;

  *unitsQuantity = 1.0f;

  if (!traits) return NULL;

  if (prettyValue == NULL) {
    for (trait = traits; trait->type && trait->data; ++trait) {
      if (trait->type != BEUI_TRAIT_VALUE_UNITS) continue;

      unit = trait->data;

      if (unit->quantity == 1.0f) {
        return unit->name;
      }
    }

    return NULL;
  }

  *prettyValue = 0.0f;

  for (trait = traits; trait->type && trait->data; ++trait) {
    if (trait->type != BEUI_TRAIT_VALUE_UNITS) continue;

    unit = trait->data;

    prettyValueCandidate = value / unit->quantity;

    if (
      *prettyValue == 0.0f ||
      (
        (fabs(prettyValueCandidate) < fabs(*prettyValue) && fabs(prettyValueCandidate) > 0.999f))
        || (fabs(*prettyValue) <= 0.999f && fabs(*prettyValue) < fabs(prettyValueCandidate))
      )
    {
      *prettyValue = prettyValueCandidate;
      lastUnit = unit->name;
      *unitsQuantity = unit->quantity;
    }
  }

  if (lastUnit == NULL) *prettyValue = value;

  return lastUnit;
}

float UIK_ParseAccordingToTraits(const beuiSettingExtraTraits_t* traits, const char* value) {
  const beuiSettingExtraTraits_t* trait;
  const beuiTraitUnits_t* unit;
  const beuiTraitAlias_t* alias;
  float rawValue;
  char unitsString[32];
  const char* units;

  if (!traits) return atof(value);

  // We shall look for aliases first. Aliases are not created for using them as values,
  // but this function is called whenever "enter" key is pressed with whatever string was
  // in edit box passed.

  for (trait = traits; trait->type && trait->data; ++trait) {
    if (trait->type != BEUI_TRAIT_VALUE_ALIAS) continue;

    alias = trait->data;

    if (!Q_stricmp(alias->alias, value)) {
      return atof(alias->value);
    }
  }

  // Now look for quantities
  if ( 1
    && Q_sscanf(value, "%f%s", &rawValue, unitsString) != 2
    && Q_sscanf(value, "%f %s", &rawValue, unitsString) != 2
  ) {
    return atof(value);
  }

  units = unitsString;

  // Trim trailing spaces
  while (*units == ' ') ++units;

  if (*units == '\0') return rawValue;

  for (trait = traits; trait->type && trait->data; ++trait) {
    if (trait->type != BEUI_TRAIT_VALUE_UNITS) continue;

    unit = trait->data;

    if (!Q_stricmp(unit->name, units)) {
      return rawValue * unit->quantity;
    }
  }

  return rawValue;
}
