# The script lives in the launcher's branch, beside the code that reads its manifest.
import os, runpy, sys
sys.argv[0] = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "wt-wifi", "scripts", "xbox", "montar_ultima.py"))
runpy.run_path(sys.argv[0], run_name="__main__")
