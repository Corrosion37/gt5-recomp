// Small questions to a service on the net (the time trial's board, the parties): a line of JSON there and one back.
using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace Gt5Launcher
{
    static class Net
    {
        // done on the window's thread: the HTTP status (0: not reached) and the answer, empty when there is none.
        public static void Call(Hub A, string method, string url, Dictionary<string, object> body, string token, Action<int, Dictionary<string, object>> done)
        {
            if (A.Look) { A.Later(delegate { done(0, new Dictionary<string, object>()); }); return; }
            string json = body == null ? null : new JavaScriptSerializer().Serialize(body);
            ThreadPool.QueueUserWorkItem(delegate
            {
                Dictionary<string, object> d; int status = Exec(method, url, json, token, out d);
                A.Later(delegate { done(status, d); });
            });
        }
        public static int Exec(string method, string url, string json, string token, out Dictionary<string, object> answer)
        {
            int status = 0; string text = null;
            try
            {
                ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072;                // TLS 1.2
                var rq = (HttpWebRequest)WebRequest.Create(url);
                rq.Method = method; rq.Timeout = rq.ReadWriteTimeout = 10000; rq.UserAgent = "GT5Launcher";
                if (!string.IsNullOrEmpty(token)) rq.Headers["Authorization"] = "Bearer " + token;
                if (json != null)
                {
                    byte[] b = Encoding.UTF8.GetBytes(json); rq.ContentType = "application/json"; rq.ContentLength = b.Length;
                    using (var s = rq.GetRequestStream()) s.Write(b, 0, b.Length);
                }
                else if (method == "POST") rq.ContentLength = 0;
                HttpWebResponse r;
                try { r = (HttpWebResponse)rq.GetResponse(); }
                catch (WebException e) { r = e.Response as HttpWebResponse; if (r == null) throw; }   // 4xx and 5xx still say why
                using (r) using (var sr = new StreamReader(r.GetResponseStream(), Encoding.UTF8)) { status = (int)r.StatusCode; text = sr.ReadToEnd(); }
            }
            catch { status = 0; text = null; }
            answer = (text == null ? null : ModTools.Json(text)) ?? new Dictionary<string, object>();
            return status;
        }
    }
}
