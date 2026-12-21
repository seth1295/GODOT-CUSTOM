import json, math, statistics, sys
from pathlib import Path
qa=Path(sys.argv[1] if len(sys.argv)>1 else r'D:\GROK\MaterialPhysicsLab\qa')
def pt(a,p):return sorted(a)[min(len(a)-1,math.ceil(p*len(a))-1)]
summary=[]
for f in sorted((qa/'captures').glob('*/metrics.json')):
    record=json.loads(f.read_text(encoding='utf8'));rows=record['rows']; info={'case':f.parent.name,'frames':len(rows),'edits':record['samples_edited'],'peak_moving_mg':record['peak_moving_mg']}
    for key in ['real_frame_us','native_step_us','journal_and_paste_us','frame_wait_us','viewport_cpu_ms','viewport_gpu_ms','godot_memory_bytes','video_bytes','active']:
        values=[r[key] for r in rows if isinstance(r.get(key),(int,float)) and math.isfinite(r[key])]
        if values:info[key]={'mean':statistics.mean(values),'p50':pt(values,.5),'p95':pt(values,.95),'p99':pt(values,.99),'peak':max(values)}
    after=record['after'];info['geological_residual_mg']=after['imported_mg']-after['exported_mg']-after['parked_mg']-after['settled_mg']-after['moving_mg']
    info['actual_renders']=all((f.parent/p).exists() for p in ['before.png','after.png'])
    summary.append(info)
(qa/'review-summary.json').write_text(json.dumps(summary,indent=2))
if len(summary)!=11 or any(not r['actual_renders'] or r['geological_residual_mg'] for r in summary):raise SystemExit('Missing review cases, renders or nonzero geological residual.')
print('MPL_REVIEW_SUMMARY_OK',len(summary),'Power mode not interrogated; scene costs and native simulation costs are distinct.')
