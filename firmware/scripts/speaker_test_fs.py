Import('env')
# Integrated dashboard assets plus the three existing manual/event WAV clips.
env.Replace(PROJECT_DATA_DIR=env.subst('$PROJECT_DIR') + '/Test-Codes/Power-Path-Safe/speaker-data')
