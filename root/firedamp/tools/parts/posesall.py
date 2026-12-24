"""Assembly examples only. The engine turns the moving fittings itself."""
from joints_a import pin

POSES = {}
MOVES = {}

# The tongue lags the bell on both swings. Its upper joint is 22 below the hook.
for name, angle, tongue in [('still', 0, 0), ('left', 32, 6), ('right', -32, -6)]:
    shell = ('bell', 0, 0, angle)
    POSES['bell-'+name] = [('clapper', *pin(shell, 0, 22), tongue), shell]
    POSES['lever-'+name] = [('lever-base', 0, 0, 0), ('lever-arm', 0, -5, angle)]
    chain = [('link', 0, 0, angle)]
    for _ in range(3):
        chain.append(('link', *pin(chain[-1], 0, 6), angle))
    POSES['lamp-'+name] = chain+[('lantern', *pin(chain[-1], 0, 6), angle*.72)]

# Singles are pinned as in play, so each can be judged at one pixel per cell.
for item in ('keg', 'barrel', 'bowl', 'coil', 'coil-on', 'eye-open', 'eye-shut',
             'tally', 'heart', 'salt', 'gift'):
    POSES[item] = [(item, 0, 0, 0)]
