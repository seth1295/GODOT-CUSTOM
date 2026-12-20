extends RefCounted
# Small replication snapshot. The host chooses the seed and epoch and
# broadcasts the same SI weather keys and timed events to every peer.
const VERSION=1
var history:Dictionary
var ocean
var epoch_tick:int
var tick_rate:int
var serial:int=0

func configure(seed_number:int,large:bool,epoch:int,rate:int)->bool:
	if rate<1 or rate>1000:
		return false
	var candidate=ClassDB.instantiate("MinamoOcean")
	if not candidate or not candidate.configure(256,large,seed_number):
		return false
	epoch_tick=epoch
	tick_rate=rate
	ocean=candidate
	serial=0
	history={"version":VERSION,"seed":seed_number,"large":large,"epoch":epoch,"rate":rate,"actions":[]}
	return true

func seconds(host_tick:int)->float:
	return float(host_tick-epoch_tick)/tick_rate

func apply_event(sequence:int,command:String,parameters:Array)->bool:
	if sequence!=serial+1 or not ocean:
		return false
	match command:
		"medium":
			if parameters.size()!=2 or not ocean.set_medium(parameters[0],parameters[1]):
				return false
		"storm":
			if parameters.size()!=6 or not ocean.set_squall(parameters[0],parameters[1],parameters[2],parameters[3],parameters[4],parameters[5]):
				return false
		"key":
			if parameters.size()!=5 or not ocean.add_weather(parameters[0],parameters[1],parameters[2],parameters[3],parameters[4]):
				return false
		"packet":
			if parameters.size()!=7 or not ocean.inject(parameters[0],parameters[1],parameters[2],parameters[3],parameters[4],parameters[5],parameters[6]):
				return false
		_:
			return false
	history.actions.append([sequence,command,parameters.duplicate(true)])
	serial=sequence
	return true

func add(command:String,parameters:Array)->bool:
	return apply_event(serial+1,command,parameters)

func snapshot()->PackedByteArray:
	return var_to_bytes(history)

# Call on a new session before attaching the renderer. Failed replays are discarded.
func restore(bytes:PackedByteArray)->bool:
	if ocean!=null or bytes.size()>1048576:
		return false
	var source=bytes_to_var(bytes)
	if typeof(source)!=TYPE_DICTIONARY or source.get("version",0)!=VERSION or not source.has_all(["seed","large","epoch","rate","actions"]):
		return false
	if typeof(source.actions)!=TYPE_ARRAY or source.actions.size()>256:
		return false
	if not configure(source.seed,source.large,source.epoch,source.rate):
		return false
	for action in source.actions:
		if typeof(action)!=TYPE_ARRAY or action.size()!=3 or not apply_event(action[0],action[1],action[2]):
			ocean=null
			history={}
			return false
	return true
