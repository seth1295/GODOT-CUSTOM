"""Run the standalone native voxel acceptance suite. Build separately. All builds/tests are scoped to this worktree."""
import argparse,datetime,hashlib,json,os,pathlib,shutil,subprocess,sys,time
p=argparse.ArgumentParser()
p.add_argument('--editor',type=pathlib.Path,required=True)
p.add_argument('--template',type=pathlib.Path)
p.add_argument('--archive',type=pathlib.Path)
p.add_argument('--out',type=pathlib.Path,required=True)
p.add_argument('--phase',choices=['editor','export','benchmark'],required=True)
a=p.parse_args(); here=pathlib.Path(__file__).resolve().parent; demo=here/'demo'; tests=here/'tests'
out=a.out.resolve();out.mkdir(parents=True,exist_ok=True); editor=a.editor.resolve()
saved=pathlib.Path(os.environ.get('APPDATA',''))/'Godot'/'app_userdata'/'GODOT-CUSTOM 05 Native Voxel Tools'/'native05-results'
records=[]
def run(label, cmd, markers=(),limit=180):
 log=out/(label+'.log'); start=time.monotonic()
 with log.open('w',encoding='utf8') as f:
  f.write('COMMAND: '+subprocess.list2cmdline([str(c) for c in cmd])+'\n');f.flush()
  pr=subprocess.Popen([str(c) for c in cmd],stdout=f,stderr=subprocess.STDOUT,cwd=demo)
  try:rc=pr.wait(timeout=limit)
  except subprocess.TimeoutExpired:
   # Stop only this directly launched acceptance binary. Never search for/kill other Godot jobs.
   pr.terminate();pr.wait();rc=-1
 txt=log.read_text(encoding='utf8',errors='replace')
 rec={'label':label,'exit':rc,'seconds':round(time.monotonic()-start,2),'missing':[m for m in markers if m not in txt],
      'errors':[l for l in txt.splitlines() if any(s in l for s in ('SCRIPT ERROR:', 'Parse Error:', 'FATAL:', 'ERROR:'))]}
 if label=='upstream-native-tests':
  # Pinned upstream deliberately calls these failing APIs. Only classify the exact diagnostic
  # while in its own negative test; all other errors, incomplete execution and crashes still fail.
  expected={
   "test_voxel_graph_issue471":"ERROR: The graph requires at least one input node matching 'test_input' (InputX). Add the missing node or remove the input in I/O settings.",
   "test_voxel_graph_empty_image":"ERROR: No compiled graph available",
   "test_fast_noise_2_empty_encoded_node_tree":"ERROR: Encoded node tree is empty.",
   "test_voxel_mesh_sdf_issue463":'ERROR: Condition "!zylann::godot::try_get(d, "res", res)" is true.',
   "test_voxel_stream_sqlite_transaction_recovery":"ERROR: cannot start a transaction within a transaction",
  }
  active=''; seen=set(); unexpected=[]; rec['expected_diagnostics']=[]
  for line in txt.splitlines():
   if line.startswith('Running test '):active=line.split('`')[1]
   if line not in rec['errors']:continue
   if active not in seen and line==expected.get(active):
    rec['expected_diagnostics'].append({'test':active,'message':line});seen.add(active)
   else:unexpected.append(line)
  rec['errors']=unexpected
 rec['ok']=rc==0 and not rec['missing'] and not rec['errors'];records.append(rec)
 (out/(a.phase+'-checks.json')).write_text(json.dumps(records,indent=2))
 print(label,rec['ok'],rc,'missing',rec['missing'],'errors',rec['errors'][:3],flush=True)
 return rec['ok']
video=['--rendering-method','forward_plus','--rendering-driver','vulkan','--resolution','1600x900','--audio-driver','Dummy','--disable-vsync']
common=[editor,'--path',demo]
if a.phase=='editor':
 if not run('fresh-editor-import',common+['--headless','--import'],limit=240):sys.exit(1)
 run('visible-full-editor',common+['--editor','--quit-after','120','--resolution','1200x800'],limit=100)
 run('upstream-native-tests',common+video+['--run_voxel_tests','--script',tests/'idle.gd'],['Voxel tests begin','Voxel tests end'],limit=240)
 db='user://native05-accept-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.sqlite'
 for mode in ('write','verify'):
  run('native-cross-chunk-'+mode,common+['--headless','--script',tests/'native_access.gd','--','--mode='+mode,'--database='+db],['NATIVE05_ACCESS_RESULT','"failures":0'])
 if a.archive:run('real-island-native-base',common+['--headless','--script',tests/'native_height_provider.gd','--','--archive='+str(a.archive.resolve())],['NATIVE05_NTBASE','"failures":0'])
 # Use a separate immutable-origin snapshot of the actual earlier GDExtension QA save if available.
 legacy_db=pathlib.Path(os.environ['APPDATA'])/'Godot'/'app_userdata'/'MazeWorld - Ground Pad'/'mazeworld_qa_20cm_12000mm.sqlite'
 if legacy_db.is_file():
  if run('copy-original-QA-save',[sys.executable,here/'prepare_legacy_fixture.py',legacy_db,out]):
   run('read-legacy-QA-save',common+['--headless','--script',tests/'legacy_save.gd','--','--manifest='+str(out/'legacy-qa-manifest.json')],['NATIVE05_LEGACY','"failures":0'])
 else:print('Historical QA save not present; legacy compatibility check was not run.',flush=True)
 # Deliberate fresh processes for restart acceptance, NOT the performance benchmark.
 for cm,mode,reset in [(10,'full',True),(10,'persist',False),(10,'reset',True),(20,'bench',True),(25,'bench',True)]:
  run(f'original-{cm}-{mode}',common+video+['--','--qa='+mode,'--voxel-cm='+str(cm)]+(['--reset-terrain'] if reset else []),['TERRAIN_READY','QA COMPLETE failures=0'],limit=220)
 run('transition-masks-render',common+video+['--script',tests/'lod_surface.gd'],['NATIVE05_LOD'],limit=150)
 if saved.is_dir():
  for f in saved.iterdir():
   if f.is_file() and f.suffix in ('.png','.json'):shutil.copyfile(f,out/f.name)
elif a.phase=='benchmark':
 run('warmed-three-profiles-one-launch',common+video+['--script',tests/'warmed_profiles.gd'],['NATIVE05_SUITE','"launches":1','"failures":0'],limit=520)
else:
 if not a.template or not a.template.is_file():sys.exit("Provide the matching non-Mono template")
 exp=out/'windows-export';exp.mkdir(exist_ok=True)
 text='[preset.0]\nname="Native 05 Windows"\nplatform="Windows Desktop"\nrunnable=true\nadvanced_options=false\nexport_filter="all_resources"\ninclude_filter="*.rf,*.json,*.gdshader"\nexclude_filter="zylann_testing_dir/*"\nexport_path=""\n[preset.0.options]\ncustom_template/debug="'+a.template.resolve().as_posix()+'"\nbinary_format/embed_pck=false\napplication/modify_resources=false\n'
 (demo/'export_presets.cfg').write_text(text,encoding='utf8')
 exe=exp/'VoxelTools05.exe'
 run('export-debug',common+['--headless','--export-debug','Native 05 Windows',exe],limit=240)
 if exe.is_file() and exe.with_suffix('.pck').is_file():
  run('native-export-dig-and-fill',[exe]+video+['--','--qa=bench','--voxel-cm=20','--reset-terrain'],['QA COMPLETE failures=0','TERRAIN_READY'],limit=210)
 else:sys.exit('missing export')
sys.exit(0 if records and all(r['ok'] for r in records) else 1)

