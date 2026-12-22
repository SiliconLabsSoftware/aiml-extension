/***************************************************************************/ /**
 * @file
 * @brief Audio classifier application config
 *******************************************************************************
 * # License
 * <b>Copyright 2022 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc.  Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement.  This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 ******************************************************************************/

#ifndef AUDIO_CLASSIFIER_CONFIG_H
#define AUDIO_CLASSIFIER_CONFIG_H

// Model, frontend, and postprocessing parameters: autogen/sl_ml_keyword_spotting_on_off_v3_config.h
// (from config/compiler/keyword_spotting_on_off_v3.mlconf parameters.*).
// Activity sensitivity: parameters.postprocessing.wake.sensitivity in the same .mlconf.

// <o MAX_CATEGORY_COUNT> Max number of categories supported.
// <i> Default: 32
#define MAX_CATEGORY_COUNT 32

// <o MAX_RESULT_COUNT> Max number of results supported.
// <i> Default: 50
#define MAX_RESULT_COUNT 50

// <<< end of configuration section >>>

#endif  // AUDIO_CLASSIFIER_CONFIG_H
