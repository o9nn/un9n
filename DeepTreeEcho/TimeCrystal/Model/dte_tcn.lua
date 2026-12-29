-- Time Crystal Neuron Architecture
-- Context: deep tree echo agent
-- Structure: [3,4,3,3]
-- Cycle Length: 1716.000s

require 'nn'

-- Build hierarchical model
tcn = nn.Sequential()

-- Domain: dendrite
dendrite = nn.Sequential()
  -- layer_1
  layer_1 = nn.Concat(1)
    -- Ax (ultra_fast, 0.008s)
    -- Context: reservoir_state_propagation
    -- Pr-Ch(3) (ultra_fast, 0.008s)
    -- Context: sensory_sample_channel
    -- Io-Ch (fast, 0.026s)
    -- Context: input_gate
    -- Li (fast, 0.026s)
    -- Context: reservoir_leak
    -- Ax (fast, 0.026s)
    -- Context: echo_propagation
    -- Me (medium_fast, 0.052s)
    -- Context: membrane_boundary
    -- Ac (medium_fast, 0.052s)
    -- Context: proprioceptive_antenna
    -- Li (medium_fast, 0.052s)
    -- Context: body_schema_surface
  dendrite:add(layer_1)
  -- layer_2
  layer_2 = nn.Concat(1)
    -- Io-Ch (fast, 0.026s)
    -- Context: input_gate
    -- Li (fast, 0.026s)
    -- Context: reservoir_leak
    -- Ax (fast, 0.026s)
    -- Context: echo_propagation
    -- Me (medium_fast, 0.052s)
    -- Context: membrane_boundary
    -- Ac (medium_fast, 0.052s)
    -- Context: proprioceptive_antenna
    -- Li (medium_fast, 0.052s)
    -- Context: body_schema_surface
    -- AIS[3] (medium, 0.11s)
    -- Context: action_initiation
    -- An-n (medium, 0.11s)
    -- Context: local_pattern_detection
    -- En-re-Mi (medium, 0.11s)
    -- Context: interoceptive_energy_budget
  dendrite:add(layer_2)
  -- layer_3
  layer_3 = nn.Concat(1)
    -- Me (medium_fast, 0.052s)
    -- Context: membrane_boundary
    -- Ac (medium_fast, 0.052s)
    -- Context: proprioceptive_antenna
    -- Li (medium_fast, 0.052s)
    -- Context: body_schema_surface
    -- AIS[3] (medium, 0.11s)
    -- Context: action_initiation
    -- An-n (medium, 0.11s)
    -- Context: local_pattern_detection
    -- En-re-Mi (medium, 0.11s)
    -- Context: interoceptive_energy_budget
    -- Ch-Co (medium_slow, 0.16s)
    -- Context: nested_shell_recursion
    -- Ac (medium_slow, 0.16s)
    -- Context: sensorimotor_contingency
    -- Se-n (medium_slow, 0.16s)
    -- Context: afferent_perception
  dendrite:add(layer_3)
  -- layer_4
  layer_4 = nn.Concat(1)
    -- AIS[3] (medium, 0.11s)
    -- Context: action_initiation
    -- An-n (medium, 0.11s)
    -- Context: local_pattern_detection
    -- En-re-Mi (medium, 0.11s)
    -- Context: interoceptive_energy_budget
    -- Ch-Co (medium_slow, 0.16s)
    -- Context: nested_shell_recursion
    -- Ac (medium_slow, 0.16s)
    -- Context: sensorimotor_contingency
    -- Se-n (medium_slow, 0.16s)
    -- Context: afferent_perception
    -- Ca (slow, 0.25s)
    -- Context: working_memory_buffer
    -- Mu-p (slow, 0.25s)
    -- Context: cross_reservoir_coupling
    -- Fi-lo (slow, 0.25s)
    -- Context: prediction_error_feedback
  dendrite:add(layer_4)
tcn:add(dendrite)

-- Domain: soma
soma = nn.Sequential()
  -- layer_1
  layer_1 = nn.Concat(1)
    -- Ch-Co (medium_slow, 0.16s)
    -- Context: nested_shell_recursion
    -- Ac (medium_slow, 0.16s)
    -- Context: sensorimotor_contingency
    -- Se-n (medium_slow, 0.16s)
    -- Context: afferent_perception
    -- Ca (slow, 0.25s)
    -- Context: working_memory_buffer
    -- Mu-p (slow, 0.25s)
    -- Context: cross_reservoir_coupling
    -- Fi-lo (slow, 0.25s)
    -- Context: prediction_error_feedback
    -- Rh (very_slow, 0.33s)
    -- Context: stream_phase_rhythm
    -- Ep (very_slow, 0.33s)
    -- Context: salience_polarization
    -- Io (very_slow, 0.33s)
    -- Context: neurochemical_modulation
  soma:add(layer_1)
  -- layer_2
  layer_2 = nn.Concat(1)
    -- Ca (slow, 0.25s)
    -- Context: working_memory_buffer
    -- Mu-p (slow, 0.25s)
    -- Context: cross_reservoir_coupling
    -- Fi-lo (slow, 0.25s)
    -- Context: prediction_error_feedback
    -- Rh (very_slow, 0.33s)
    -- Context: stream_phase_rhythm
    -- Ep (very_slow, 0.33s)
    -- Context: salience_polarization
    -- Io (very_slow, 0.33s)
    -- Context: neurochemical_modulation
    -- Bu (ultra_slow, 0.5s)
    -- Context: action_commitment
    -- Au (ultra_slow, 0.5s)
    -- Context: homeostatic_regulation
    -- Gl-S (ultra_slow, 0.5s)
    -- Context: triadic_synchronization
  soma:add(layer_2)
  -- layer_3
  layer_3 = nn.Concat(1)
    -- Rh (very_slow, 0.33s)
    -- Context: stream_phase_rhythm
    -- Ep (very_slow, 0.33s)
    -- Context: salience_polarization
    -- Io (very_slow, 0.33s)
    -- Context: neurochemical_modulation
    -- Bu (ultra_slow, 0.5s)
    -- Context: action_commitment
    -- Au (ultra_slow, 0.5s)
    -- Context: homeostatic_regulation
    -- Gl-S (ultra_slow, 0.5s)
    -- Context: triadic_synchronization
    -- Me-Rh (slowest, 1.0s)
    -- Context: cognitive_step_clock
    -- Fi-lo (slowest, 1.0s)
    -- Context: reflective_feedback
    -- Ui-p (slowest, 1.0s)
    -- Context: global_context
  soma:add(layer_3)
  -- layer_4
  layer_4 = nn.Concat(1)
    -- Bu (ultra_slow, 0.5s)
    -- Context: action_commitment
    -- Au (ultra_slow, 0.5s)
    -- Context: homeostatic_regulation
    -- Gl-S (ultra_slow, 0.5s)
    -- Context: triadic_synchronization
    -- Me-Rh (slowest, 1.0s)
    -- Context: cognitive_step_clock
    -- Fi-lo (slowest, 1.0s)
    -- Context: reflective_feedback
    -- Ui-p (slowest, 1.0s)
    -- Context: global_context
    -- Ax (ultra_fast, 0.008s)
    -- Context: reservoir_state_propagation
    -- Pr-Ch(3) (ultra_fast, 0.008s)
    -- Context: sensory_sample_channel
  soma:add(layer_4)
tcn:add(soma)

-- Domain: axon
axon = nn.Sequential()
  -- layer_1
  layer_1 = nn.Concat(1)
    -- Me-Rh (slowest, 1.0s)
    -- Context: cognitive_step_clock
    -- Fi-lo (slowest, 1.0s)
    -- Context: reflective_feedback
    -- Ui-p (slowest, 1.0s)
    -- Context: global_context
    -- Ax (ultra_fast, 0.008s)
    -- Context: reservoir_state_propagation
    -- Pr-Ch(3) (ultra_fast, 0.008s)
    -- Context: sensory_sample_channel
    -- Io-Ch (fast, 0.026s)
    -- Context: input_gate
    -- Li (fast, 0.026s)
    -- Context: reservoir_leak
    -- Ax (fast, 0.026s)
    -- Context: echo_propagation
  axon:add(layer_1)
  -- layer_2
  layer_2 = nn.Concat(1)
    -- Ax (ultra_fast, 0.008s)
    -- Context: reservoir_state_propagation
    -- Pr-Ch(3) (ultra_fast, 0.008s)
    -- Context: sensory_sample_channel
    -- Io-Ch (fast, 0.026s)
    -- Context: input_gate
    -- Li (fast, 0.026s)
    -- Context: reservoir_leak
    -- Ax (fast, 0.026s)
    -- Context: echo_propagation
    -- Me (medium_fast, 0.052s)
    -- Context: membrane_boundary
    -- Ac (medium_fast, 0.052s)
    -- Context: proprioceptive_antenna
    -- Li (medium_fast, 0.052s)
    -- Context: body_schema_surface
  axon:add(layer_2)
  -- layer_3
  layer_3 = nn.Concat(1)
    -- Io-Ch (fast, 0.026s)
    -- Context: input_gate
    -- Li (fast, 0.026s)
    -- Context: reservoir_leak
    -- Ax (fast, 0.026s)
    -- Context: echo_propagation
    -- Me (medium_fast, 0.052s)
    -- Context: membrane_boundary
    -- Ac (medium_fast, 0.052s)
    -- Context: proprioceptive_antenna
    -- Li (medium_fast, 0.052s)
    -- Context: body_schema_surface
    -- AIS[3] (medium, 0.11s)
    -- Context: action_initiation
    -- An-n (medium, 0.11s)
    -- Context: local_pattern_detection
    -- En-re-Mi (medium, 0.11s)
    -- Context: interoceptive_energy_budget
  axon:add(layer_3)
  -- layer_4
  layer_4 = nn.Concat(1)
    -- Me (medium_fast, 0.052s)
    -- Context: membrane_boundary
    -- Ac (medium_fast, 0.052s)
    -- Context: proprioceptive_antenna
    -- Li (medium_fast, 0.052s)
    -- Context: body_schema_surface
    -- AIS[3] (medium, 0.11s)
    -- Context: action_initiation
    -- An-n (medium, 0.11s)
    -- Context: local_pattern_detection
    -- En-re-Mi (medium, 0.11s)
    -- Context: interoceptive_energy_budget
    -- Ch-Co (medium_slow, 0.16s)
    -- Context: nested_shell_recursion
    -- Ac (medium_slow, 0.16s)
    -- Context: sensorimotor_contingency
    -- Se-n (medium_slow, 0.16s)
    -- Context: afferent_perception
  axon:add(layer_4)
tcn:add(axon)

