import sys, os; sys.path.insert(0, os.path.dirname(__file__))
import h5test
frame = int(sys.argv[2]) if len(sys.argv) > 2 else 200
keys = sys.argv[3] if len(sys.argv) > 3 else ''
s = h5test.make_snapshot(sys.argv[1], frame, keys)
print('snapshot', sys.argv[1], 'base', hex(s.base), 'ds', hex(s.ds))
