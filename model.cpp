#include <iostream>
#include <algorithm>
#include <cstring>
#include <unordered_set>
#include <unordered_map>
#include <chrono>
#include <filesystem>
#include <vector>
#include "dataModel_new.h"
#include "fstlibModified.h"

using namespace std;

chrono::microseconds duration{0};

void chooseTarTagkByQueryLog()
{
    DataModel& dataModel = dataModels.back();
    unordered_map<string, unsigned> tagkScorePre;
    unordered_map<string, unordered_map<string, unsigned>> tagvFreq;
    unsigned tarTagkCnt = 0;

    for(auto& tmpSk : tmpSks)
    {
        for(auto& tagkv : tmpSk)
        {
            auto res = tagkScorePre.find(tagkv.first);
            if(res == tagkScorePre.end())
            {
                auto mk_it = mkInfo.find(dataModel.metric + tagkv.first);
                if(mk_it != mkInfo.end())
                {
                    tarTagkCnt++;
                    tagkScorePre.insert(make_pair(tagkv.first, mk_it->second));
                }
                else
                {
                    tagkScorePre.insert(make_pair(tagkv.first, 0x7fffffffU));
                }
            }

            auto v_it = tagvFreq.find(tagkv.first);
            if(v_it == tagvFreq.end())
            {
                unordered_map<string, unsigned> tmpMap;
                tmpMap[tagkv.second] = 1U;
                tagvFreq[tagkv.first] = move(tmpMap);
            }
            else
            {
                auto sub_it = v_it->second.find(tagkv.second);
                if(sub_it == v_it->second.end())
                    v_it->second[tagkv.second] = 1U;
                else
                    sub_it->second += 1U;
            }
        }
    }

    vector<pair<string, unsigned>> tagkScore(tagkScorePre.begin(), tagkScorePre.end());
    sort(tagkScore.begin(), tagkScore.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second < b.second;
        });

    if(CARD_SORT)
    {
        vector<pair<string, size_t>> tagkCard;
        for(auto& entry : tagvFreq)
        {
            tagkCard.emplace_back(entry.first, entry.second.size());
        }
        sort(tagkCard.begin(), tagkCard.end(),
            [](const pair<string,size_t>& a, const pair<string,size_t>& b)
            {
                return a.second > b.second;
            });

        unordered_map<string, int> disc;
        for(int i = 0; i < static_cast<int>(tagkCard.size()); i++)
        {
            disc[tagkCard[i].first] = i;
        }
        for(auto& tmpSk : tmpSks)
        {
            vector<pair<int, string>> vec;
            vec.reserve(tmpSk.size());
            for(auto& kv : tmpSk)
            {
                vec.emplace_back(disc[kv.first], kv.second);
            }
            sort(vec.begin(), vec.end(),
                [](const pair<int,string>& a, const pair<int,string>& b)
                {
                    return a.first < b.first;
                });
            for(size_t idx = 0; idx < tmpSk.size(); idx++)
            {
                tmpSk[idx] = make_pair(tagkCard[vec[idx].first].first, vec[idx].second);
            }
        }
    }
    else
    {
        unordered_map<string, int> disc;
        for(int i = 0; i < static_cast<int>(tagkScore.size()); i++)
        {
            disc[tagkScore[i].first] = i;
        }
        for(auto& tmpSk : tmpSks)
        {
            vector<pair<int, string>> vec;
            vec.reserve(tmpSk.size());
            for(auto& kv : tmpSk)
            {
                vec.emplace_back(disc[kv.first], kv.second);
            }
            sort(vec.begin(), vec.end(),
                [](const pair<int,string>& a, const pair<int,string>& b)
                {
                    return a.first < b.first;
                });
            for(size_t idx = 0; idx < tmpSk.size(); idx++)
            {
                tmpSk[idx] = make_pair(tagkScore[vec[idx].first].first, vec[idx].second);
            }
        }
    }

    for(size_t i = 0; i < tagkScore.size(); i++)
    {
        dataModel.tagkSet.insert(tagkScore[i].first);
        if(i < tarTagkCnt)
        {
            dataModel.tarTagk.push_back(tagkScore[i].first);
            auto& subMap = tagvFreq[tagkScore[i].first];
            vector<pair<string, unsigned>> tmpVec(subMap.begin(), subMap.end());
            sort(tmpVec.begin(), tmpVec.end(),
                [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
                {
                    return a.second > b.second;
                });

            unsigned cntAll = 0;
            unsigned cntNow = 0;
            for(auto& item : tmpVec)
            {
                if(item.second > 0)
                {
                    cntAll += item.second;
                    tagvFreqFile << i << '/' << tmpVec.size() << ' '
                        << dataModel.metric << "  " << tagkScore[i].first << ": "
                        << item.first << ' ' << item.second << '\n';
                    mkvSum += item.second;
                }
            }

            set<string> tmpSet;
            for(auto& item : tmpVec)
            {
                if(firstTurn && (cntNow * 10U > cntAll * 9U))
                {
                    auto af_it = attrTagvFreq.find(item.first);
                    if(af_it == attrTagvFreq.end())
                        attrTagvFreq[item.first] = item.second;
                    else
                        af_it->second += item.second;
                }
                else if(!firstTurn && (cntNow * 10U <= cntAll *9U))
                {
                    tmpSet.insert(item.first);
                }
                cntNow += item.second;
            }
            if(!firstTurn)
            {
                dataModel.tarTagv[tagkScore[i].first] = move(tmpSet);
            }
        }
        else
        {
            if(firstTurn)
            {
                auto& subMap = tagvFreq[tagkScore[i].first];
                for(auto& item : subMap)
                {
                    auto af_it = attrTagvFreq.find(item.first);
                    if(af_it == attrTagvFreq.end())
                        attrTagvFreq[item.first] = item.second;
                    else
                        af_it->second += item.second;
                }
            }
            dataModel.attrTagk.push_back(tagkScore[i].first);
        }
    }
}

ofstream outfile1("target_mk");

void chooseTarTagkByDF()
{
    DataModel& dataModel = dataModels.back();
    unordered_map<string, unsigned> tagkScorePre;
    unordered_map<string, unordered_map<string, unsigned>> tagvFreq;

    for(auto& tmpSk : tmpSks)
    {
        for(auto& tagkv : tmpSk)
        {
            auto df_it = dfRank.find(tagkv.first);
            if(df_it == dfRank.end())
            {
                cout << tagkv.first << endl;
            }
            auto res = tagkScorePre.find(tagkv.first);
            if(res == tagkScorePre.end())
            {
                tagkScorePre[tagkv.first] = df_it->second;
            }

            auto v_it = tagvFreq.find(tagkv.first);
            if(v_it == tagvFreq.end())
            {
                unordered_map<string, unsigned> tmpMap;
                tmpMap[tagkv.second] = 1U;
                tagvFreq[tagkv.first] = move(tmpMap);
            }
            else
            {
                auto sub_it = v_it->second.find(tagkv.second);
                if(sub_it == v_it->second.end())
                    v_it->second[tagkv.second] = 1U;
                else
                    sub_it->second += 1U;
            }
        }
    }

    vector<pair<string, unsigned>> tagkScore(tagkScorePre.begin(), tagkScorePre.end());
    sort(tagkScore.begin(), tagkScore.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second < b.second;
        });

    for(auto& item : tagkScore)
    {
        dataModel.tagkSet.insert(item.first);
        if(item.second <= tarTagkPos)
        {
            outfile1 << dataModel.metric << ' ' << item.first << '\n';
            dataModel.tarTagk.push_back(item.first);
            auto& subMap = tagvFreq[item.first];
            vector<pair<string, unsigned>> tmpVec(subMap.begin(), subMap.end());
            sort(tmpVec.begin(), tmpVec.end(),
                [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
                {
                    return a.second > b.second;
                });

            unsigned cntAll = 0;
            unsigned cntNow = 0;
            for(auto& p : tmpVec)
            {
                if(p.second > 10U)
                    cntAll += p.second;
            }
            set<string> tmpSet;
            for(auto& p : tmpVec)
            {
                tagvFreqFile << dataModel.metric << ' ' << item.first << ' ' << p.first << '\n';
                tmpSet.insert(p.first);
                cntNow += p.second;
                if(cntNow * 10U > cntAll *9U)
                    break;
            }
            dataModel.tarTagv[item.first] = move(tmpSet);
        }
        else
        {
            dataModel.attrTagk.push_back(item.first);
        }
    }
}

void chooseTarTagk()
{
    DataModel& dataModel = dataModels.back();
    unordered_map<string, set<string>> tagkCardPre;
    unordered_map<string, unsigned> tagkFreq;
    unordered_map<string, unsigned> tagvFreq;

    for(auto& tmpSk : tmpSks)
    {
        for(auto& tagkv : tmpSk)
        {
            auto card_it = tagkCardPre.find(tagkv.first);
            if(card_it == tagkCardPre.end())
            {
                set<string> st;
                st.insert(tagkv.second);
                tagkCardPre[tagkv.first] = move(st);
            }
            else
            {
                card_it->second.insert(tagkv.second);
            }

            auto f_it = tagkFreq.find(tagkv.first);
            if(f_it == tagkFreq.end())
                tagkFreq[tagkv.first] = 1U;
            else
                f_it->second++;

            if(tagkv.first == "poz_kpg_blvls_grdcu")
            {
                auto v_it = tagvFreq.find(tagkv.second);
                if(v_it == tagvFreq.end())
                    tagvFreq[tagkv.second] =1U;
                else
                    v_it->second++;
            }
        }
    }

    vector<pair<string, double>> tagkScore;
    tagkScore.reserve(tagkCardPre.size());
    for(auto& entry : tagkCardPre)
    {
        double card = static_cast<double>(entry.second.size());
        double freq = static_cast<double>(tagkFreq[entry.first]);
        tagkScore.emplace_back(entry.first, card / freq);
    }

    vector<pair<string, unsigned>> tagVec(tagvFreq.begin(), tagvFreq.end());
    sort(tagVec.begin(), tagVec.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second < b.second;
        });
    for(auto& p : tagVec)
    {
        cout << p.first << ' ' << p.second << '\n';
    }

    sort(tagkScore.begin(), tagkScore.end(),
        [](const pair<string,double>& a, const pair<string,double>& b)
        {
            return a.second < b.second;
        });

    unordered_map<string, int> discCard;
    for(int i =0; i < static_cast<int>(tagkScore.size()); i++)
    {
        discCard[tagkScore[i].first] = i;
    }

    for(auto& tmpSk : tmpSks)
    {
        vector<pair<int, string>> vec;
        vec.reserve(tmpSk.size());
        for(auto& kv : tmpSk)
        {
            vec.emplace_back(discCard[kv.first], kv.second);
        }
        sort(vec.begin(), vec.end(),
            [](const pair<int,string>& a, const pair<int,string>& b)
            {
                return a.first < b.first;
            });
        for(size_t idx = 0; idx < tmpSk.size(); idx++)
        {
            tmpSk[idx] = make_pair(tagkScore[vec[idx].first].first, vec[idx].second);
        }
    }

    for(size_t i = 0; i < tagkScore.size(); i++)
    {
        dataModel.tagkSet.insert(tagkScore[i].first);
        if(i <= tagkScore.size() /5U)
        {
            dataModel.tarTagk.push_back(tagkScore[i].first);
        }
        else
        {
            dataModel.attrTagk.push_back(tagkScore[i].first);
        }
    }
}

void genDataModel(const string& metric)
{
    DataModel tmpDataModel;
    tmpDataModel.metric = metric;
    dataModels.push_back(move(tmpDataModel));
    chooseTarTagkByQueryLog();

    if(firstTurn)
    {
        groups.clear();
        tmpSks.clear();
        return;
    }

    DataModel& dataModel = dataModels.back();
    unordered_map<string, unsigned> tagsList2GroupId;

    for(auto& tmpSk : tmpSks)
    {
        auto t0 = chrono::system_clock::now();
        vector<pair<string, string>> tarTagkvList;
        vector<string> attrTagvList;

        for(auto& tagkv : tmpSk)
        {
            auto tv_it = dataModel.tarTagv.find(tagkv.first);
            if(tv_it != dataModel.tarTagv.end())
            {
                if(tv_it->second.count(tagkv.second) == 0)
                {
                    tarTagkvList.emplace_back(make_pair(tagkv.first, "\u001E"));
                    attrTagvList.push_back(tagkv.second);
                }
                else
                {
                    tarTagkvList.push_back(tagkv);
                }
            }
            else
            {
                attrTagvList.push_back(tagkv.second);
            }
        }

        string tagsList = metric;
        for(auto& p : tarTagkvList)
        {
            tagsList += p.first;
            tagsList += p.second;
        }
        auto t1 = chrono::system_clock::now();
        duration += chrono::duration_cast<chrono::microseconds>(t1 - t0);

        string tagkListStr;
        for(auto& tagkv : tmpSk)
        {
            tagkListStr += tagkv.first + "\u001F";
        }

        unsigned tagkListId;
        auto kl_it = tagkLists.find(tagkListStr);
        if(kl_it == tagkLists.end())
        {
            tagkLists[tagkListStr] = tagkListId = static_cast<unsigned>(id2tagkList.size());
            id2tagkList.push_back(tagkListStr);
        }
        else
        {
            tagkListId = kl_it->second;
        }

        auto group_it = tagsList2GroupId.find(tagsList);
        unsigned groupId;
        if(group_it == tagsList2GroupId.end())
        {
            Group g;
            g.tarTags = tarTagkvList;
            g.seriesKey.emplace_back(make_pair(tagkListId, attrTagvList));
            groups.push_back(move(g));
            groupId = static_cast<unsigned>(groups.size() - 1);
            tagsList2GroupId[tagsList] = groupId;

            for(auto& p : tarTagkvList)
            {
                auto t2 = chrono::system_clock::now();
                auto ts_it = tagk2TagvSetId.find(p.first);
                if(ts_it == tagk2TagvSetId.end())
                {
                    vector<unsigned> posting;
                    postings.push_back(posting);
                    postings.back().push_back(groupId + allGroupCount);
                    unordered_map<string, unsigned> tagvSet;
                    tagvSet[p.second] = static_cast<unsigned>(postings.size()-1);
                    tagv2PostingId.push_back(move(tagvSet));
                    tagk2TagvSetId[p.first] = static_cast<unsigned>(tagv2PostingId.size()-1);
                }
                else
                {
                    auto& subMap = tagv2PostingId[ts_it->second];
                    auto sub_it = subMap.find(p.second);
                    if(sub_it == subMap.end())
                    {
                        vector<unsigned> posting;
                        postings.push_back(posting);
                        postings.back().push_back(groupId + allGroupCount);
                        subMap[p.second] = static_cast<unsigned>(postings.size()-1);
                    }
                    else
                    {
                        postings[sub_it->second].push_back(groupId + allGroupCount);
                    }
                }
                auto t3 = chrono::system_clock::now();
                duration += chrono::duration_cast<chrono::microseconds>(t3 - t2);
            }
        }
        else
        {
            groupId = group_it->second;
            groups[groupId].seriesKey.emplace_back(make_pair(tagkListId, attrTagvList));
        }
    }

    filesystem::path filePath("allGroups");
    ofstream outfile("allGroups", ios::app);
    ofstream groupInfo("groupInfo", ios::app);
    ofstream multiTagvFile("multiTagv", ios::app);

    for(auto& g : groups)
    {
        auto oldSize = filesystem::file_size(filePath);
        if(MULTI_TAGV)
        {
            for(size_t j =0; j < g.tarTags.size(); j++)
            {
                if(j != 0) multiTagvFile << '\u001D';
                multiTagvFile << g.tarTags[j].first << '\u001F' << g.tarTags[j].second;
            }
            multiTagvFile << '\n';
        }

        for(auto& skEntry : g.seriesKey)
        {
            if(TAGK_LIST)
            {
                outfile << skEntry.first << ' ';
            }
            else
            {
                outfile << id2tagkList[skEntry.first] << ' ';
            }

            if(!MULTI_TAGV)
            {
                for(size_t k =0; k < g.tarTags.size(); k++)
                {
                    if(k !=0) outfile << '\u001F';
                    outfile << g.tarTags[k].second;
                }
            }

            for(size_t k = 0; k < skEntry.second.size(); k++)
            {
                if(k !=0) outfile << '\u001F';
                auto dict_it = tagvDict.find(skEntry.second[k]);
                if(!SINGLE_TAGV || dict_it == tagvDict.end())
                {
                    outfile << skEntry.second[k];
                }
                else
                {
                    outfile << '\u001E' << dict_it->second;
                }
            }
            outfile << '\n';
        }
        auto newSize = filesystem::file_size(filePath);
        groupInfo << (newSize - oldSize) << '\n';
    }

    outfile.close();
    groupInfo.close();
    dataModel.groupRangeL = allGroupCount;
    allGroupCount += static_cast<unsigned>(groups.size());
    dataModel.groupRangeR = allGroupCount - 1U;

    groups.clear();
    tmpSks.clear();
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
            tagkFreq[tagk] =1U;
        else
            it->second++;
    }
    infile.close();

    vector<pair<string, unsigned>> vec(tagkFreq.begin(), tagkFreq.end());
    sort(vec.begin(), vec.end(),
        [](const pair<string,unsigned>& a, const pair<string,unsigned>& b)
        {
            return a.second > b.second;
        });

    tarTagkPos = vec[vec.size() / 3U].second;
    for(auto& p : vec)
    {
        dfRank[p.first] = p.second;
    }
    ofstream df_feature("df_feature");
    for(auto& p : vec)
    {
        df_feature << p.first << " " << p.second << '\n';
    }
    df_feature.close();
}

void readFile(const string& filename)
{
    auto t0 = chrono::system_clock::now();
    ifstream infile(filename);
    char sk[LEN], metric[LEN], tagk[LEN], tagv[LEN];
    string lastMetric = "Siannodel";

    while(infile.getline(sk, LEN - 1))
    {
        vector<pair<string, string>> tmpSk;
        unsigned i;
        for(i =1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }
        metric[i-1] = '\0';

        if(metric != lastMetric)
        {
            auto t1 = chrono::system_clock::now();
            duration += chrono::duration_cast<chrono::microseconds>(t1 - t0);
            if(lastMetric != "Siannodel")
            {
                genDataModel(lastMetric);
            }
            lastMetric = metric;
            t0 = chrono::system_clock::now();
        }

        bool now_tagk = true;
        unsigned j = 0;
