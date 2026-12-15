// Windows .NET Framework, no plug-in, microphone or external audio files.
using System;
using System.IO;
using System.Text;
using System.Collections.Generic;
using System.Diagnostics;
using System.Net.WebSockets;
using System.Security.Cryptography;
using System.Threading;
using System.Web.Script.Serialization;
using Map = System.Collections.Generic.Dictionary<string,object>;

static class Probe {
    const int Rate = 44100, MaxSeconds = 600, MaxOutput = 160;
    const double Budget = .25;
    static readonly JavaScriptSerializer Json = new JavaScriptSerializer { MaxJsonLength = 128*1024*1024 };
    static readonly Uri Endpoint = new Uri("wss://api.openai.com/v1/responses");
    static void Check(bool ok, string what) { if (!ok) throw new InvalidDataException(what); }

    // Local history owns only contiguous completed turns. An unsuccessful send
    // never advances the cursor. Rebuild from these items if the parent is lost.
    class Turn {
        public int Start, Seconds;
        public byte[] Audio;
        public string Text, Reply;
        public int End { get { return Start+Seconds; } }
        public object Input() {
            return new { role="user", content=new object[] {
                new { type="input_text", text=Text },
                new { type="input_audio", audio_url="data:audio/wav;base64,"+Convert.ToBase64String(Audio) }
            }};
        }
    }
    class History {
        readonly int trimSeconds;
        public History(int trim=60) {
            Check(trim>=0 && trim<MaxSeconds,"Invalid rollover interval");
            trimSeconds=trim;
        }
        public readonly Queue<Turn> Items = new Queue<Turn>();
        public int Cursor, Origin;
        public string Parent;
        public bool NeedsReplay(Turn t) {
            Check(t.Start==Cursor && t.Seconds>0 && t.Seconds<=MaxSeconds,"Discontinuous audio");
            return Parent==null || t.End-Origin>MaxSeconds;
        }
        // Drop whole turns only. A new parent cannot selectively forget
        // audio, so trimming also requires replaying the retained timeline.
        int Cutoff(Turn t) {
            return t.End-Origin>MaxSeconds ? Math.Max(Origin+trimSeconds,t.End-MaxSeconds) : Origin;
        }
        public IEnumerable<Turn> Retained(Turn t) {
            foreach (Turn old in Items)
                if (old.Start>=Cutoff(t)) yield return old;
        }
        public string Frame(Turn t) {
            bool rebuild=NeedsReplay(t);
            var input=new List<object>();
            if (rebuild) {
                foreach (var old in Retained(t)) {
                    input.Add(old.Input());
                    input.Add(new {role="assistant",content=old.Reply});
                }
            }
            input.Add(t.Input());
            var body=new Map {
                {"type","response.create"}, {"model","gpt-6.3-astra"}, {"store",false},
                {"reasoning",new {effort="low"}}, {"max_output_tokens",MaxOutput},
                {"instructions","Hear these consecutive clips as one performance. Follow the last user instruction. [QUIET] is an intentional silent response. Answer concisely."},
                {"input",input}
            };
            if (!rebuild) body["previous_response_id"]=Parent;
            return Json.Serialize(body);
        }
        public void Commit(Turn t,string id,string reply) {
            NeedsReplay(t);
            Check(!String.IsNullOrEmpty(id) && !String.IsNullOrWhiteSpace(reply),"Missing response");
            int cutoff=Cutoff(t);
            while (Items.Count>0 && Items.Peek().Start<cutoff) Items.Dequeue();
            t.Reply=reply;
            Items.Enqueue(t);
            Origin=Items.Peek().Start;
            Cursor=t.End;
            Parent=id;
        }
    }

    static byte[] Wave(short[] audio) {
        using (var m=new MemoryStream())
        using (var w=new BinaryWriter(m)) {
            w.Write(Encoding.ASCII.GetBytes("RIFF")); w.Write(36+audio.Length*2);
            w.Write(Encoding.ASCII.GetBytes("WAVEfmt ")); w.Write(16);
            w.Write((short)1); w.Write((short)1); w.Write(Rate); w.Write(Rate*2);
            w.Write((short)2); w.Write((short)16); w.Write(Encoding.ASCII.GetBytes("data"));
            w.Write(audio.Length*2);
            byte[] bytes=new byte[audio.Length*2];
            Buffer.BlockCopy(audio,0,bytes,0,bytes.Length);
            w.Write(bytes);
            return m.ToArray();
        }
    }
    static void Strike(short[] pcm, double start, int pitch, double length) {
        int offset=(int)(start*Rate);
        double freq=440*Math.Pow(2,(pitch-69)/12.0);
        for (int i=0;i<length*Rate && i+offset<pcm.Length;i++) {
            double t=i/(double)Rate, angle=2*Math.PI*freq*t;
            double envelope=Math.Min(1,t*300)*Math.Exp(-2*t)*Math.Min(1,(length-t)*60);
            double sample=Math.Sin(angle)+.35*Math.Sin(2*angle)+.15*Math.Sin(3*angle);
            pcm[offset+i]+=(short)(7000*envelope*sample);
        }
    }
    static Turn Segment(int n,int cursor) {
        var t=new Turn {Start=cursor,Seconds=n==0 ? 10 : 5};
        short[] pcm=new short[Rate*t.Seconds];
        var clues=new StringBuilder();
        if (n==0 || n==4) {
            int[] notes={88,84,81,76,72,69,64};
            for (int k=0;k<t.Seconds/5;k++)
                for(int i=0;i<notes.Length;i++)
                    Strike(pcm,5*k+i*.55,notes[i]+(n==0?0:5),.18);
        } else {
            clues.Append("Generated MIDI (ms, note numbers, velocity). ");
            for (int i=0;i<16;i++) {
                int bass=36+new int[]{0,5,7,3}[(n+i/4)%4];
                foreach (int pitch in new int[]{bass,bass+7}) {
                    Strike(pcm,i*.3,pitch,.28);
                    clues.AppendFormat("{0},{1},84 ",i*300,pitch);
                }
            }
        }
        t.Text=clues.ToString()+(n<3 ? "Listen and reply exactly [QUIET]." :
            n==3 ? "From the very first audio clip only, describe its melodic direction, register, articulation, number of notes per figure and how many times the figure sounded. Under 35 words." :
            "Compare the latest audio with the very first excerpt. Is there a return? Describe what changed, including direction of any transposition, and what stayed the same. Under 40 words.");
        t.Audio=Wave(pcm);
        return t;
    }

    static string Read(ClientWebSocket ws,CancellationToken ct) {
        var buf=new byte[16384];
        using(var data=new MemoryStream()) {
            for (;;) {
                var part=ws.ReceiveAsync(new ArraySegment<byte>(buf),ct).GetAwaiter().GetResult();
                Check(part.MessageType==WebSocketMessageType.Text,"Unexpected socket closure or binary data");
                data.Write(buf,0,part.Count);
                Check(data.Length<4*1024*1024,"Oversized response event");
                if(part.EndOfMessage) return Encoding.UTF8.GetString(data.ToArray());
            }
        }
    }
    static int Count(Map m,string key) {
        object o;
        Check(m.TryGetValue(key,out o) && o is int && (int)o>=0,"Missing usage: "+key);
        return (int)o;
    }
    static double Cost(int input,int cached,int writes,int output) {
        Check(cached+writes<=input,"Invalid usage");
        return (8.0*(input-cached-writes)+.4*cached+10.0*writes+40.0*output)/1e6;
    }
    static string Credential(bool launcher) {
        if (!launcher) return Environment.GetEnvironmentVariable("OPENAI_API_KEY");
        string path=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"AstraListener","openai.dpapi");
        byte[] raw=ProtectedData.Unprotect(File.ReadAllBytes(path),null,DataProtectionScope.CurrentUser);
        try { return Encoding.UTF8.GetString(raw); } finally { Array.Clear(raw,0,raw.Length); }
    }
    // Force a full rebuild with the opening supplied only as sound. The
    // intervening silent replies are scripted, not paid calls.
    static Turn TenMinutes(History h) {
        var opening=Segment(0,0);
        h.Commit(opening,"offline","[QUIET]");
        var middle=Segment(1,10);
        for(int i=0;i<117;i++) {
            var part=new Turn {Start=h.Cursor,Seconds=5,Text="Listen.",Audio=middle.Audio};
            h.Commit(part,"offline","[QUIET]");
        }
        h.Parent=null;
        var last=Segment(4,h.Cursor);
        last.Text="Describe the very first musical figure from the opening clip and how many times it sounded. Compare the final clip to it. Include contour, articulation and any transposition. Under 50 words.";
        Check(last.End==600,"Duration");
        return last;
    }
    static void Live(bool launcher,bool capacity) {
        System.Net.ServicePointManager.SecurityProtocol=System.Net.SecurityProtocolType.Tls12;
        var history=new History();
        double spent=0;
        int tokens=0;
        using(var ws=new ClientWebSocket()) {
            string key=Credential(launcher);
            Check(!String.IsNullOrWhiteSpace(key),"Key unavailable");
            ws.Options.SetRequestHeader("Authorization","Bearer "+key);
            using(var connect=new CancellationTokenSource(15000))
                ws.ConnectAsync(Endpoint,connect.Token).GetAwaiter().GetResult();
            Console.WriteLine("Connected");
            for(int i=0;i<(capacity?1:5);i++) {
                // Reserve a generous margin for the next synthetic clip and
                // history. This is an estimate, not a provider billing cap.
                int ceiling=capacity ? 20000 : tokens+1600;
                if (spent+Cost(ceiling,0,ceiling,MaxOutput)>Budget)
                    throw new InvalidDataException("Estimated budget reached");
                Turn turn=capacity ? TenMinutes(history) : Segment(i,history.Cursor);
                byte[] frame=Encoding.UTF8.GetBytes(history.Frame(turn));
                using(var timeout=new CancellationTokenSource(capacity?120000:45000)) {
                    var watch=Stopwatch.StartNew();
                    var ct=timeout.Token;
                    ws.SendAsync(new ArraySegment<byte>(frame),WebSocketMessageType.Text,true,ct).GetAwaiter().GetResult();
                    long upload=watch.ElapsedMilliseconds, first=-1;
                    while (true) {
                        var ev=(Map)Json.DeserializeObject(Read(ws,ct));
                        string type=(string)ev["type"];
                        if(type=="response.output_text.delta" && first<0) first=watch.ElapsedMilliseconds;
                        if(type=="error" || type=="response.failed" || type=="response.incomplete") {
                            var obj=ev.ContainsKey("response")?(Map)ev["response"]:ev;
                            var error=obj.ContainsKey("error") ? obj["error"] as Map : obj;
                            string code=error!=null && error.ContainsKey("code") ? Convert.ToString(error["code"]) : "";
                            if(!System.Text.RegularExpressions.Regex.IsMatch(code,"^[a-z_]{1,64}$")) code="unknown";
                            throw new InvalidDataException(type+" "+code);
                        }
                        if(type!="response.completed") continue;
                        var response=(Map)ev["response"];
                        var usage=(Map)response["usage"];
                        var detail=(Map)usage["input_tokens_details"];
                        int input=Count(usage,"input_tokens"), output=Count(usage,"output_tokens");
                        int cached=Count(detail,"cached_tokens"), writes=Count(detail,"cache_write_tokens");
                        tokens=input+output;
                        spent+=Cost(input,cached,writes,output);
                        var answer=new StringBuilder();
                        foreach(Map item in (object[])response["output"]) {
                            if((string)item["type"]!="message") continue;
                            foreach(Map content in (object[])item["content"])
                                if((string)content["type"]=="output_text") answer.Append(content["text"]);
                        }
                        string reply=answer.ToString().Trim();
                        Console.WriteLine("{0}-{1}s bytes={2} upload/first/done ms={3}/{4}/{5} input={6} cached={7} writes={8} output={9} running USD={10:F6}",
                            turn.Start,turn.End,frame.Length,upload,first,watch.ElapsedMilliseconds,input,cached,writes,output,spent);
                        if(!capacity && i<3) Check(reply=="[QUIET]","Unexpected early observation; recall trial invalid");
                        Console.WriteLine(reply);
                        history.Commit(turn,(string)response["id"],reply);
                        break;
                    }
                }
            }
            using(var stop=new CancellationTokenSource(3000))
                ws.CloseOutputAsync(WebSocketCloseStatus.NormalClosure,"done",stop.Token).GetAwaiter().GetResult();
        }
    }
    static void Offline() {
        var h=new History();
        long bytes=0;
        for(int i=0;i<5;i++) {
            Turn t=Segment(i,h.Cursor);
            string frame=h.Frame(t);
            var obj=(Map)Json.DeserializeObject(frame);
            Check(!(bool)obj["store"] && ((object[])obj["input"]).Length==1,"Unexpected replay");
            Check(i==0 ? !obj.ContainsKey("previous_response_id") : (string)obj["previous_response_id"]=="id"+(i-1),"Lost parent");
            Check(t.Audio.Length==44+t.Seconds*Rate*2 && BitConverter.ToInt32(t.Audio,24)==Rate &&
                BitConverter.ToInt16(t.Audio,22)==1 && BitConverter.ToInt16(t.Audio,34)==16,"Bad WAV");
            if(i==0) Check(!t.Text.Contains("MIDI"),"Opening disclosed");
            if(i==2) {
                h.Parent=null;
                var replay=(Map)Json.DeserializeObject(h.Frame(t));
                Check(!replay.ContainsKey("previous_response_id") && ((object[])replay["input"]).Length==5,"Bad reconnect");
                Check(h.Cursor==t.Start,"Rebuild advanced cursor");
            }
            bytes+=t.Audio.Length-44;
            h.Commit(t,"id"+i,"[QUIET]");
        }
        Check(bytes==30*Rate*2 && Math.Abs(Cost(1000,300,100,20)-.00672)<.0000001,"Accounting");
        var final=TenMinutes(new History());
        Check(final.Start==595 && final.Audio.Length==441044,"Capacity test input");
        Timeline(0,120);
        Timeline(60,10);
        Timeline(120,5);
        Project(100);
        Project(250);
        Project(500);
        Project(1000);
        // A late request from a previous cursor cannot advance this take.
        bool rejected=false;
        try { h.Commit(Segment(1,10),"stale","old"); }
        catch (InvalidDataException) { rejected=true; }
        Check(rejected && h.Cursor==30 && h.Parent=="id4","Stale commit");
        Check(Math.Abs(Cost(1545,1326,183,40)-.0042484)<.0000001,"Observed cache accounting");
        Console.WriteLine("PASS: mono PCM, ordered quiet parents, simulated reconnect, rollover, stale results and cost.");
    }
    // Illustrative standard pricing only. New input includes turn metadata.
    static void Project(int evidence) {
        int previous=0;
        double hot=0, cold=0, missed=0;
        for(int i=1;i<=119;i++) {
            int input=600+100*(i+1)+evidence*i+17*(i-1);
            hot+=Cost(input,previous,input-previous,17);
            cold+=Cost(input,0,0,17);
            missed+=Cost(input,0,input,17);
            previous=input;
        }
        Console.WriteLine("10 min projection, {0} text tokens/turn: ideal cache USD {1:F2}, ordinary USD {2:F2}, all writes USD {3:F2}",evidence,hot,cold,missed);
    }
    static void Timeline(int trim,int expected) {
        var h=new History(trim);
        int rebuilds=0;
        long uploaded=0;
        for(int i=0;i<240;i++) {
            // Tiny indexed payloads exercise the actual history serializer
            // without allocating gigabytes of test WAVs.
            var t=new Turn {Start=h.Cursor,Seconds=5,Audio=new byte[]{(byte)i},Text="chunk "+i};
            bool rebuild=h.NeedsReplay(t);
            if (rebuild && i>0) rebuilds++;
            var frame=(Map)Json.DeserializeObject(h.Frame(t));
            var inputs=(object[])frame["input"];
            Check(frame.ContainsKey("previous_response_id")==!rebuild,"Wrong rollover parent");
            int first=i-(inputs.Length-1)/2;
            if (!rebuild) Check(first==i,"Extra incremental data");
            for(int j=first;j<=i;j++) {
                var item=(Map)inputs[2*(j-first)];
                var content=(object[])item["content"];
                Check((string)((Map)content[0])["text"]=="chunk "+j,"Wrong evidence order");
                Check(((string)((Map)content[1])["audio_url"]).EndsWith(","+Convert.ToBase64String(new byte[]{(byte)j})),"Wrong audio");
                if (j<i) Check((string)((Map)inputs[2*(j-first)+1])["content"]==(j%3==0?"reply "+j:"[QUIET]"),"Missing reply");
                uploaded+=5*Rate*2;
            }
            h.Commit(t,"id"+i,i%3==0?"reply "+i:"[QUIET]");
            Check(h.Cursor-h.Origin<=MaxSeconds && h.Items.Count*5==h.Cursor-h.Origin,"Unbounded history or gap");
            if(rebuild) Check(first*5==h.Origin,"Stale replay");
        }
        Check(rebuilds==expected && h.Origin==600,"Rollover count");
        Console.WriteLine("20 min, trim={0}s, rebuilds={1}, estimated base64 audio={2:F1} MiB",trim,rebuilds,uploaded*4.0/3/1048576);
    }
    static int Main(string[] args) {
        try {
            Offline();
            if(args.Length==0) return 0;
            Check((args.Length==1 || (args.Length==2 && args[1]=="--capacity")) && (args[0]=="--live" || args[0]=="--launcher-live"),"Bad arguments");
            Live(args[0]=="--launcher-live",args.Length==2);
            return 0;
        } catch(Exception e) {
            for (Exception err=e; err!=null; err=err.InnerException) {
                var web=err as System.Net.WebException;
                if(web!=null) {
                    var response=web.Response as System.Net.HttpWebResponse;
                    Console.Error.WriteLine("HTTP {0} {1}",web.Status,response==null ? 0 : (int)response.StatusCode);
                }
                var socket=err as WebSocketException;
                if(socket!=null) Console.Error.WriteLine("WebSocket {0} {1}",socket.WebSocketErrorCode,socket.NativeErrorCode);
            }
            Console.Error.WriteLine(e is InvalidDataException ? e.Message : e.GetType().Name+" (no retry)");
            return 1;
        }
    }
}
