local changeset = {}

local function is_si91x_project()
  if slc.is_provided('device_si91x') then
    return true
  end
  return slc.is_selected('sleeptimer_si91x')
    or slc.is_selected('si91x_memory_default_config')
    or slc.is_selected('si91x_mem_config_3')
    or slc.is_selected('SIWG917M111MGTBA')
end

local SI91X_IOSTREAM_TRANSPORTS = {
  'iostream_vuart_si91x',
  'iostream_debug_si91x',
  'iostream_rtt_si91x',
  'iostream_swo_si91x',
  'iostream_uart_si91x',
  'iostream_rtt',
  'iostream_stdio',
  'iostream_dummy',
  'iostream_cpc',
}

local function has_iostream_transport()
  for _, component_id in ipairs(SI91X_IOSTREAM_TRANSPORTS) do
    if slc.is_selected(component_id) then
      return true
    end
  end
  return false
end

-- Projects may pull in platform iostream only at regenerate (TFLM debug). Si91x needs a
-- transport before validation passes on Simplicity SDK 2026.12+.
local function should_add_vuart()
  if not is_si91x_project() then
    return false
  end
  if has_iostream_transport() and not slc.is_selected('iostream_uart_si91x') then
    return false
  end
  if slc.is_selected('iostream')
    or slc.is_selected('ml_model')
    or slc.is_selected('sl_runtime_tflm')
    or slc.is_selected('fe_audio')
  then
    return true
  end
  -- ML SoC examples (audio, etc.) without iostream selected yet at upgrade time.
  return slc.is_selected('ml_compiler') or slc.is_provided('ml_compiler')
end

if not should_add_vuart() then
  return changeset
end

if slc.is_selected('iostream_uart_si91x') then
  table.insert(changeset, {
    ['component'] = 'iostream_uart_si91x',
    ['package'] = 'wiseconnect3_sdk',
    ['vendor'] = 'silabs',
    ['action'] = 'remove',
  })
end

if not slc.is_selected('iostream_vuart_si91x') then
  table.insert(changeset, {
    ['component'] = 'iostream_vuart_si91x',
    ['package'] = 'wiseconnect3_sdk',
    ['vendor'] = 'silabs',
    ['action'] = 'add',
    ['status'] = 'automatic',
    ['description'] = [[
Added IO Stream VUART for SiWx91x. SDK 2026.12 no longer autoselects this driver; it is
required so platform_core iostream (for example from TensorFlow Lite Micro debug logging)
has an iostream_transport provider.
]],
  })
end

return changeset