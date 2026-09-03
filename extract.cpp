#include <algorithm>
#include <iomanip>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include "extract.h"

using namespace std;

ofstream features_file;
ofstream lowFreqMetricFeaturesFile;

void pre(const string& filename)
{
    ifstream infile(filename);
    ofstream outfile("metricTagk");
    unordered_map<string, short> mp;

    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";
    unsigned long long cntAll = 0;
    unsigned long long cntMetricSize = 0;
    vector<pair<string, pair<unsigned, unsigned>>> metricFeatureVec;

    while(infile.getline(sk, LEN - 1))
    {
        cntAll++;
        cntMetricSize++;
        unsigned i;
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }
        metric[i-1] = '\0';

        if(metric != lastMetric)
        {
            if(lastMetric != "Siannodel")
            {
                for(auto& mk : mp)
                {
                    outfile << lastMetric << ' ' << mk.first << '\n';
                }
                metricFeatureVec.emplace_back(make_pair(lastMetric, make_pair(static_cast<unsigned>(cntMetricSize), static_cast<unsigned>(mp.size()))));
                mp.clear();
            }
            lastMetric = metric;
            cntMetricSize = 1;
        }

        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                string tagk_str(tagk);
                if(mp.find(tagk_str) == mp.end())
                {
                    mp.insert(make_pair(tagk_str, static_cast<short>(0)));
                }
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F' && sk[i-1] != '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
    }

    for(auto& mk : mp)
    {
        outfile << metric << ' ' << mk.first << '\n';
    }
    mp.clear();
    metricFeatureVec.emplace_back(make_pair(metric, make_pair(static_cast<unsigned>(cntMetricSize), static_cast<unsigned>(mp.size()))));

    infile.close();
    outfile.close();
    cout << "all serieskeys count: " << cntAll << endl;

    sort(metricFeatureVec.begin(), metricFeatureVec.end(),
        [](const pair<string, pair<unsigned,unsigned>>& x, const pair<string, pair<unsigned,unsigned>>& y)
        {
            return x.second.first > y.second.first;
        });

    unsigned long long cntNow = 0;
    ofstream mfFile("MetricFeatures");
    for(size_t i = 0; i < metricFeatureVec.size(); i++)
    {
        if(cntNow * 100 <= cntAll * 95)
        {
            highFreqMetric.insert(metricFeatureVec[i].first);
        }
        else
        {
            lowFreqMetric.insert(metricFeatureVec[i].first);
        }
        cntNow += metricFeatureVec[i].second.first;
    }

    for(auto& entry : metricFeatureVec)
    {
        auto it = metricAccessCnt.find(entry.first);
        unsigned access = (it == metricAccessCnt.end()) ? 0U : it->second;
        mfFile << entry.first << ' ' << entry.second.first << ' ' << entry.second.second << ' ' << access << '\n';
    }
    mfFile.close();
}

void df(const string& filename)
{
    ifstream infile(filename);
    unordered_map<string, unsigned> tagkFreq;
    string metric, tagk;
    double tmp;
    while(infile >> metric)
    {
        infile >> tagk >> tmp >> tmp >> tmp;
        auto it = tagkFreq.find(tagk);
        if(it == tagkFreq.end())
            tagkFreq.insert(make_pair(tagk, 1U));
        else
            it->second += 1;
    }
    infile.close();

    vector<pair<string, unsigned>> vec(tagkFreq.begin(), tagkFreq.end());
    sort(vec.begin(), vec.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second > b.second;
        });

    tarTagkPos = vec[vec.size() / 3].second;
    for(auto& item : vec)
    {
        dfValue.insert(item);
    }
    ofstream df_feature("df_feature");
    for(auto& item : vec)
    {
        df_feature << item.first << " " << item.second << '\n';
    }
    df_feature.close();
}

void queryLogRead(const string& filename, double ratio)
{
    ifstream yFile(filename);
    string metric, tagk;
    unsigned num;
    unsigned long long cntAll = 0;
    unsigned long long cntNow = 0;

    while(yFile >> metric)
    {
        yFile >> tagk >> num;
        cntAll += num;
    }
    yFile.close();

    yFile.open(filename);
    while(yFile >> metric)
    {
        yFile >> tagk >> num;
        auto it = metricAccessCnt.find(metric);
        if(it == metricAccessCnt.end())
            metricAccessCnt.insert(make_pair(metric, 1U));
        else
            it->second++;

        if(cntNow * 100 < cntAll * ratio)
        {
            highFreqMkInQuery.insert(make_pair(metric + tagk, num));
        }
        cntNow += num;
    }
    yFile.close();
}

void extractFeatures(const string& metric)
{
    unordered_map<string, unsigned> tagkScorePre;
    unordered_map<string, unordered_set<string>> tagkCardPre;
    unordered_map<string, unsigned> tagkFreq;

    for(auto& tmpSk : tmpSks)
    {
        for(auto& tagkv : tmpSk)
        {
            auto res1 = tagkScorePre.find(tagkv.first);
            if(dfValue.find(tagkv.first) == dfValue.end())
            {
                cout << tagkv.first << endl;
            }
            if(res1 == tagkScorePre.end())
            {
                auto df_it = dfValue.find(tagkv.first);
                tagkScorePre.insert(make_pair(tagkv.first, df_it->second));
            }

            auto freq_it = tagkFreq.find(tagkv.first);
            if(freq_it == tagkFreq.end())
                tagkFreq.insert(make_pair(tagkv.first, 1U));
            else
                freq_it->second++;

            auto card_it = tagkCardPre.find(tagkv.first);
            if(card_it == tagkCardPre.end())
            {
                unordered_set<string> st;
                st.insert(tagkv.second);
                tagkCardPre.insert(make_pair(tagkv.first, st));
            }
            else
            {
                card_it->second.insert(tagkv.second);
            }
        }
    }

    vector<pair<string, unsigned>> tagkScore(tagkScorePre.begin(), tagkScorePre.end());
    sort(tagkScore.begin(), tagkScore.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second > b.second;
        });

    vector<pair<string, unsigned>> tagkFreqVec(tagkFreq.begin(), tagkFreq.end());
    sort(tagkFreqVec.begin(), tagkFreqVec.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second > b.second;
        });

    unordered_map<string, unsigned> tagkFreqRank;
    for(unsigned i = 0; i < tagkFreqVec.size(); i++)
    {
        tagkFreqRank.insert(make_pair(tagkFreqVec[i].first, i+1));
    }

    vector<pair<string, unsigned>> tagkCardVec;
    tagkCardVec.reserve(tagkCardPre.size());
    for(auto& entry : tagkCardPre)
    {
        tagkCardVec.emplace_back(entry.first, static_cast<unsigned>(entry.second.size()));
    }
    sort(tagkCardVec.begin(), tagkCardVec.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second < b.second;
        });

    unordered_map<string, unsigned> tagkCard;
    unordered_map<string, unsigned> tagkCardRank;
    for(unsigned i = 0; i < tagkCardVec.size(); i++)
    {
        tagkCard.insert(tagkCardVec[i]);
        tagkCardRank.insert(make_pair(tagkCardVec[i].first, i));
    }

    unsigned tagkCnt = static_cast<unsigned>(tagkCardVec.size());
    unsigned dmSize = metricFreq.find(metric)->second;

    for(auto& item : tagkScore)
    {
        bool condition = (item.second >= tarTagkPos) && (highFreqMetric.count(metric) > 0);
        if(!ONLY_TARGET_FEATURES || condition)
        {
            features_file << metric << ','
                << item.first << ','
                << tagkCard[item.first] << ','
                << tagkCardRank[item.first] << ','
                << static_cast<double>(tagkCardRank[item.first]) / tagkCnt << ','
                << tagkFreq[item.first] << ','
                << tagkFreqRank[item.first] << ','
                << static_cast<double>(tagkFreqRank[item.first]) / tagkCnt << ','
                << dmSize << ','
                << dfValue[item.first] << ',';

            auto q_it = highFreqMkInQuery.find(metric + item.first);
            unsigned q_val = (q_it != highFreqMkInQuery.end()) ? q_it->second : 0U;
            features_file << q_val << '\n';
        }
        else if(item.second >= tarTagkPos)
        {
            lowFreqMetricFeaturesFile << metric << ','
                << item.first << ','
                << tagkCard[item.first] << ','
                << tagkCardRank[item.first] << ','
                << static_cast<double>(tagkCardRank[item.first]) / tagkCnt << ','
                << tagkFreq[item.first] << ','
                << tagkFreqRank[item.first] << ','
                << static_cast<double>(tagkFreqRank[item.first]) / tagkCnt << ','
                << dmSize << ','
                << dfValue[item.first] << ',';

            auto q_it = highFreqMkInQuery.find(metric + item.first);
            unsigned q_val = (q_it != highFreqMkInQuery.end()) ? q_it->second : 0U;
            lowFreqMetricFeaturesFile << q_val << '\n';
        }
    }
    tmpSks.clear();
}

void readFile(const string& filename)
{
    ifstream infile(filename);
    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";

    while(infile.getline(sk, LEN -1))
    {
        vector<pair<string, string>> tmpSk;
        unsigned i;
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }
        metric[i-1] = '\0';

        if(metric != lastMetric)
        {
            if(lastMetric != "Siannodel")
            {
                extractFeatures(lastMetric);
            }
            lastMetric = metric;
        }

        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                tmpSk.emplace_back(make_pair(string(tagk), string(tagv)));
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F' && sk[i-1] != '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
        tmpSks.emplace_back(tmpSk);
    }
    extractFeatures(metric);
    infile.close();
    cout << "Finish reading file." << endl;
}

void extraFeatures(const string& filename)
{
    ifstream infile(filename);
    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";
    unordered_map<string, unsigned> tagkFreq;
    unordered_map<string, unsigned> metricCard;

    ofstream tagkFreqFile("tagkFreq");
    ofstream metricCardFile("metricCard");

    while(infile.getline(sk, LEN - 1))
    {
        vector<pair<string, string>> tmpSk;
        unsigned i;
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }
        metric[i-1] = '\0';

        if(metric != lastMetric)
        {
            if(lastMetric != "Siannodel")
            {
                metricCardFile << lastMetric << ' ' << metricCard.size() << '\n';
            }
            lastMetric = metric;
        }

        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                string tk(tagk);
                string tv(tagv);
                if(metricCard.find(tk) == metricCard.end())
                    metricCard.insert(make_pair(tk, 0U));

                auto f_it = tagkFreq.find(tk);
                if(f_it == tagkFreq.end())
                    tagkFreq.insert(make_pair(tk,1U));
                else
                    f_it->second++;

                tmpSk.emplace_back(make_pair(tk, tv));
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F' && sk[i-1] != '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
        tmpSks.emplace_back(tmpSk);
    }
    metricCardFile << metric << ' ' << metricCard.size() << '\n';
    for(auto& entry : tagkFreq)
    {
        tagkFreqFile << entry.first << ' ' << entry.second << '\n';
    }
    metricCardFile.close();
    tagkFreqFile.close();
    infile.close();
}

void allTagsCnt(const string& filename)
{
    ifstream infile(filename);
    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";
    unordered_map<string, int> tags;
    unsigned tagsCnt = 0;

    while(infile.getline(sk, LEN - 1))
    {
        vector<pair<string, string>> tmpSk;
        unsigned i;
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }

        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                string tk(tagk);
                if(tags.find(tk) == tags.end())
                {
                    tags.insert(make_pair(tk,0));
                    tagsCnt++;
                }
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F' && sk[i-1] != '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
    }
    cout << tagsCnt << endl;
    infile.close();
}

void tagsFreqandLen(const string& filename)
{
    ifstream infile(filename);
    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";
    unordered_map<string, unsigned> tags;

    while(infile.getline(sk, LEN - 1))
    {
        vector<pair<string, string>> tmpSk;
        unsigned i;
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }

        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                string key = string(tagk) + string(tagv);
                auto it = tags.find(key);
                if(it == tags.end())
                    tags.insert(make_pair(key,1U));
                else
                    it->second++;
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F' && sk[i-1] != '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
    }

    unsigned long long totLen = 0;
    unsigned long long totFreq = 0;
    for(auto& p : tags)
    {
        totLen += p.first.size();
        totFreq += p.second;
    }
    double avgLen = static_cast<double>(totLen) / tags.size();
    double avgFreq = static_cast<double>(totFreq) / tags.size();

    unsigned cnt11 = 0, cnt01 = 0, cnt10 = 0, cnt00 = 0;
    double sc11 = 0.0, sc01 = 0.0, sc10 = 0.0, sc00 = 0.0;

    for(auto& p : tags)
    {
        bool longKey = (p.first.size() > avgLen);
        bool highFreq = (p.second > avgFreq * 10.0);
        double cost = static_cast<double>(p.first.size() * p.second) / 1e6;
        if(longKey)
        {
            if(highFreq) { cnt11++; sc11 += cost; }
            else         { cnt10++; sc10 += cost; }
        }
        else
        {
            if(highFreq) { cnt01++; sc01 += cost; }
            else         { cnt00++; sc00 += cost; }
        }
    }

    cout << cnt11 << ' ' << cnt01 << ' ' << cnt10 << ' ' << cnt00 << ' ';
    cout << fixed << setprecision(4) << avgLen << ' ' << avgFreq << '\n';
    cout << fixed << setprecision(4) << sc11 << ' ' << sc01 << ' ' << sc10 << ' ' << sc00 << '\n';
    infile.close();
}

void featuresShow(const string& filename)
{
    ifstream infile(filename);
    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";
    unordered_set<string> tagkSet;
    unordered_set<string> tagvSet;
    unordered_set<string> tagkvSet;

    unsigned skCnt = 0;
    unsigned tagPairsCnt = 0;

    while(infile.getline(sk, LEN -1))
    {
        skCnt++;
        vector<pair<string, string>> tmpSk;
        unsigned i;
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }

        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                tagkSet.insert(string(tagk));
                tagvSet.insert(string(tagv));
                tagkvSet.insert(string(tagk)+string(tagv));
                tagPairsCnt++;
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F' && sk[i-1] != '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
    }
    cout << "series key count: " << skCnt << '\n';
    cout << "tagk count: " << tagkSet.size() << '\n';
    cout << "tagv count: " << tagvSet.size() << '\n';
    cout << "tagkv count: " << tagkvSet.size() << '\n';
    cout << "avg tag pairs: " << static_cast<double>(tagPairsCnt)/static_cast<double>(skCnt) << '\n';
    infile.close();
}

int main()
{
    features_file.open(ONLY_TARGET_FEATURES ? "target_features" : "all_features");
    string filename = "/home/hst/TimescaleDB/TSDataInKFormat";
    featuresShow(filename);
    return 0;
}
