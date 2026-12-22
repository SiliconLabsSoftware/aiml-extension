/***************************************************************************//**
 * @file sl_ml_profiler_si91x_opn.h
 * @brief Map CMSIS device part macros to OPN strings for the ML profiler (internal).
 ******************************************************************************/
#ifndef SL_ML_PROFILER_SI91X_OPN_H
#define SL_ML_PROFILER_SI91X_OPN_H

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
/** Return the orderable part number string for the selected Si91x CMSIS device. */
inline const char *sli_ml_profiler_si91x_opn_cstr()
{
#if defined(PART_NUMBER)
  return PART_NUMBER;
#elif defined(SIWG917M100MGTBA)
  return "SIWG917M100MGTBA";
#elif defined(SIWG917M100XNTBA)
  return "SIWG917M100XNTBA";
#elif defined(SIWG917M110LGTBA)
  return "SIWG917M110LGTBA";
#elif defined(SIWG917M111MGTBA)
  return "SIWG917M111MGTBA";
#elif defined(SIWG917M111XGTBA)
  return "SIWG917M111XGTBA";
#elif defined(SIWG917M121XGTBA)
  return "SIWG917M121XGTBA";
#elif defined(SIWG917M141XGTBA)
  return "SIWG917M141XGTBA";
#elif defined(SIWG917Y110LGABA)
  return "SIWG917Y110LGABA";
#elif defined(SIWG917Y110LGAXA)
  return "SIWG917Y110LGAXA";
#elif defined(SIWG917Y110LGNBA)
  return "SIWG917Y110LGNBA";
#elif defined(SIWG917Y110LGNXA)
  return "SIWG917Y110LGNXA";
#elif defined(SIWG917Y111MGAB)
  return "SIWG917Y111MGAB";
#elif defined(SIWG917Y111MGABA)
  return "SIWG917Y111MGABA";
#elif defined(SIWG917Y111MGAXA)
  return "SIWG917Y111MGAXA";
#elif defined(SIWG917Y111MGNBA)
  return "SIWG917Y111MGNBA";
#elif defined(SIWG917Y111MGNXA)
  return "SIWG917Y111MGNXA";
#elif defined(SIWG917Y121MGABA)
  return "SIWG917Y121MGABA";
#elif defined(SIWG917Y121MGAXA)
  return "SIWG917Y121MGAXA";
#elif defined(SIWG917Y121MGNB)
  return "SIWG917Y121MGNB";
#elif defined(SIWG917Y121MGNBA)
  return "SIWG917Y121MGNBA";
#elif defined(SIWG917Y121MGNXA)
  return "SIWG917Y121MGNXA";
#else
  return "SIW91X";
#endif
}
/** @endcond */

#endif // SL_ML_PROFILER_SI91X_OPN_H
